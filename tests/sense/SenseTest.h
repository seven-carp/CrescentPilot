#ifndef CRESCENT_SENSE_TEST_H
#define CRESCENT_SENSE_TEST_H

#include "ScriptedSense.h"

#include <atomic>
#include <chrono>
#include <deque>
#include <future>
#include <mutex>
#include <stdexcept>
#include <utility>

namespace sense_tests {
using namespace crescent;

inline void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

class Events {
public:
    void push(SenseEvent event) {
        std::lock_guard<std::mutex> lock(mutex_);
        events_.push_back(std::move(event));
    }

    template<class T>
    T take() {
        std::lock_guard<std::mutex> lock(mutex_);
        require(!events_.empty(), "missing event");
        require(std::holds_alternative<T>(events_.front()), "wrong event type or order");
        T value = std::get<T>(std::move(events_.front()));
        events_.pop_front();
        return value;
    }

    void empty() {
        std::lock_guard<std::mutex> lock(mutex_);
        require(events_.empty(), "unexpected event");
    }

private:
    std::mutex mutex_;
    std::deque<SenseEvent> events_;
};

using namespace std::chrono_literals;
using Clock = detail::Schedule::Clock;
using Id = std::uint64_t;
constexpr Fact yellow = Fact::YellowOuterwear;
constexpr Fact suitcase = Fact::PullsSilverSuitcase;
constexpr FactValue Y = FactValue::Yes;
constexpr FactValue U = FactValue::Unknown;

inline PerceptionPlan plan(Id revision = 1, std::vector<Fact> facts = {yellow}, Id id = 7) {
    return {{id, revision}, "exit-a", std::move(facts)};
}

struct Session {
    Events events;
    std::shared_ptr<detail::Schedule> schedule = std::make_shared<detail::Schedule>();
    std::promise<void> entered, release;
    std::atomic<int> deliveries{0}, inFlight{0}, released{0};
    std::atomic<bool> overlap{false}, expired{false};
    std::unique_ptr<Sense> source;

    // Pause only the nominated callback, after the event has been copied out.
    explicit Session(int pauseAt = 0, bool fail = false) {
        schedule->manualTime = Clock::time_point{};
        source = detail::makeScriptedSense(schedule);
        struct ReceiverLifetime {
            explicit ReceiverLifetime(std::atomic<int>& counter) : count(counter) {}
            ~ReceiverLifetime() { ++count; }
            std::atomic<int>& count;
        };
        auto marker = std::make_shared<ReceiverLifetime>(released);
        source->onEvent([this, pauseAt, fail, marker](SenseEvent event) {
            if (++inFlight != 1) overlap = true;
            events.push(std::move(event));
            if (++deliveries == pauseAt) {
                entered.set_value();
                if (release.get_future().wait_for(3s) != std::future_status::ready) expired = true;
            }
            --inFlight;
            if (fail) throw std::runtime_error("intentional receiver failure");
        });
    }

    void waitForCallback() {
        require(entered.get_future().wait_for(3s) == std::future_status::ready, "callback not entered");
    }

    void waitForClose() {
        std::unique_lock<std::mutex> lock(schedule->mutex);
        require(schedule->changed.wait_for(lock, 3s, [&] { return schedule->closed; }), "not closed");
    }

    void drain() {
        std::unique_lock<std::mutex> lock(schedule->mutex);
        require(schedule->changed.wait_for(lock, 3s, [&] {
            return schedule->drained || schedule->closed;
        }), "work did not drain");
        require(!schedule->closed && !expired && !overlap && inFlight == 0, "dispatch failed");
    }

    void tick(std::chrono::seconds time) {
        std::lock_guard<std::mutex> lock(schedule->mutex);
        const auto target = Clock::time_point{} + time;
        require(target >= *schedule->manualTime, "clock moved backwards");
        schedule->manualTime = target;
        schedule->drained = false;
        schedule->changed.notify_all();
    }

    void at(std::chrono::seconds time) {
        events.empty();
        tick(time);
        drain();
    }

    PlanStatus status(PlanState state, Id id, Id revision, Id running) {
        auto s = events.take<PlanStatus>();
        require(s.key.planId == id && s.key.planRevision == revision && s.state == state &&
                s.runningRevision == running, "wrong status or plan key");
        if (state == PlanState::Rejected) require(!s.reason.empty(), "missing reason");
        return s;
    }

    void running(Id revision, Id id = 7) { status(PlanState::Running, id, revision, revision); }
    PlanStatus cancelled(Id revision) { return status(PlanState::Cancelled, 7, revision, 0); }

    void install(PerceptionPlan p = plan()) {
        const auto key = p.key;
        source->apply(std::move(p));
        drain();
        running(key.planRevision, key.planId);
        events.empty();
    }

    void sample(Id revision, FactValue coat = Y, FactValue bag = U, Id id = 7) {
        auto o = events.take<Observation>();
        require(o.key.planId == id && o.key.planRevision == revision && o.candidateRef == "A" &&
                o.yellow == coat && o.pullsSilver == bag, "wrong sample");
    }
};
}  // namespace sense_tests

#endif  // CRESCENT_SENSE_TEST_H
