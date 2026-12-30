#include "ScriptedSense.h"

#include <cstdint>
#include <cstdio>
#include <deque>
#include <iterator>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <variant>

namespace crescent {
namespace {
using namespace std::chrono_literals;
using detail::Schedule;
using Clock = Schedule::Clock;
using Command = std::variant<PerceptionPlan, std::uint64_t>;

struct Step {
    std::chrono::seconds offset;
    FactValue pullsSilver;
};
constexpr Step script[] = {{5s, FactValue::Unknown}, {10s, FactValue::Yes}, {11s, FactValue::Yes}};

struct Facts {
    bool yellow = false;
    bool suitcase = false;
};

std::optional<Facts> validate(const PerceptionPlan& plan) {
    if (!plan.key.planId || !plan.key.planRevision || plan.sourceId != "exit-a" ||
        plan.requiredFacts.empty()) return std::nullopt;
    Facts facts;
    for (Fact fact : plan.requiredFacts) {
        switch (fact) {
            case Fact::YellowOuterwear: facts.yellow = true; break;
            case Fact::PullsSilverSuitcase: facts.suitcase = true; break;
            default: return std::nullopt;
        }
    }
    return facts;
}

struct Active {
    PlanKey key;
    Facts facts;
    Clock::time_point origin;
    std::size_t next = 0;
};

class ScriptedSense final : public Sense {
public:
    ScriptedSense(std::shared_ptr<Schedule> schedule, detail::StartWorker start)
        : schedule_(std::move(schedule)) {
        if (!schedule_) throw std::invalid_argument("Sense requires a schedule");
        auto work = [this] { run(); };
        worker_ = start ? start(work) : std::thread(work);
        if (!worker_.joinable()) throw std::runtime_error("Sense worker did not start");
    }

    ~ScriptedSense() override {
        close();
        worker_.join();
    }

    void onEvent(std::function<void(SenseEvent)> handler) override {
        if (!handler) throw std::invalid_argument("Sense requires an event receiver");
        std::lock_guard<std::mutex> lock(schedule_->mutex);
        if (handler_) throw std::logic_error("Sense receiver already registered");
        handler_ = std::move(handler);
    }

    void apply(PerceptionPlan plan) override { submit(std::move(plan)); }
    void cancel(std::uint64_t id) override { submit(id); }

private:
    void submit(Command command) {
        std::lock_guard<std::mutex> lock(schedule_->mutex);
        if (schedule_->closed) return;
        if (!handler_) throw std::logic_error("Register a receiver before submitting commands");
        commands_.push_back(std::move(command));
        schedule_->drained = false;
        schedule_->changed.notify_all();
    }

    void close() {
        std::lock_guard<std::mutex> lock(schedule_->mutex);
        schedule_->closed = true;
        schedule_->changed.notify_all();
    }

    Clock::time_point now() const {
        return schedule_->manualTime ? *schedule_->manualTime : Clock::now();
    }

    PlanStatus install(const PerceptionPlan& plan) {
        const auto key = plan.key;
        const bool same = active_ && active_->key.planId == key.planId;
        const auto running = same ? active_->key.planRevision : 0;
        auto reject = [&](const char* why) {
            return PlanStatus{key, PlanState::Rejected, running, why};
        };
        const auto facts = validate(plan);
        if (!facts) return reject("Invalid plan, source or facts");
        if (cancelled_.count(key.planId)) return reject("Plan already cancelled");
        if (active_ && !same) return reject("Another plan is running");
        if (!active_) {
            active_ = Active{key, *facts, now()};
        } else if (key.planRevision < running) {
            return reject("Stale revision");
        } else if (key.planRevision == running) {
            if (facts->yellow != active_->facts.yellow || facts->suitcase != active_->facts.suitcase)
                return reject("Conflicting revision");
        } else {
            // A revision replaces the entire request but never restarts the script.
            active_->key = key;
            active_->facts = *facts;
        }
        return {key, PlanState::Running, key.planRevision, {}};
    }

    PlanStatus terminate(std::uint64_t id) {
        const bool running = active_ && active_->key.planId == id;
        const PlanKey key = running ? active_->key : PlanKey{id, 0};
        const auto receipt = cancelled_.try_emplace(id, PlanStatus{key, PlanState::Cancelled, 0, {}});
        if (running) active_.reset();
        return receipt.first->second;
    }

    std::optional<SenseEvent> nextEvent(std::unique_lock<std::mutex>& lock) {
        while (!schedule_->closed) {
            if (!commands_.empty()) {
                auto command = std::move(commands_.front());
                commands_.pop_front();
                if (auto* plan = std::get_if<PerceptionPlan>(&command)) return install(*plan);
                return terminate(std::get<std::uint64_t>(command));
            }

            // Command admission and taking one sample share a lock. Even when
            // several steps are overdue, recheck the queue between snapshots.
            std::optional<Clock::time_point> deadline;
            if (active_ && active_->next < std::size(script)) {
                const auto& step = script[active_->next];
                deadline = active_->origin + step.offset;
                if (now() >= *deadline) {
                    ++active_->next;
                    return Observation{active_->key, "A",
                                       active_->facts.yellow ? FactValue::Yes : FactValue::Unknown,
                                       active_->facts.suitcase ? step.pullsSilver : FactValue::Unknown};
                }
            }
            if (schedule_->manualTime) {
                schedule_->drained = true;
                schedule_->changed.notify_all();
            }
            if (deadline && !schedule_->manualTime) schedule_->changed.wait_until(lock, *deadline);
            else schedule_->changed.wait(lock);
        }
        return std::nullopt;
    }

    void run() noexcept {
        try {
            for (;;) {
                std::unique_lock<std::mutex> lock(schedule_->mutex);
                auto event = nextEvent(lock);
                if (!event) return;
                lock.unlock();
                handler_(std::move(*event));
            }
        } catch (const std::exception& error) {
            std::fprintf(stderr, "Sense stopped: %s\n", error.what());
        } catch (...) {
            std::fputs("Sense stopped: unknown exception\n", stderr);
        }
        close();
    }

    std::shared_ptr<Schedule> schedule_;
    std::deque<Command> commands_;
    std::function<void(SenseEvent)> handler_;
    std::optional<Active> active_;
    std::unordered_map<std::uint64_t, PlanStatus> cancelled_;
    std::thread worker_;
};
}  // namespace

std::unique_ptr<Sense> detail::makeScriptedSense(std::shared_ptr<Schedule> schedule, StartWorker start) {
    return std::make_unique<ScriptedSense>(std::move(schedule), start);
}

std::unique_ptr<Sense> Sense::create() {
    return detail::makeScriptedSense(std::make_shared<Schedule>());
}

}  // namespace crescent
