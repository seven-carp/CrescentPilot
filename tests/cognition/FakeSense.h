#ifndef CRESCENT_COGNITION_TESTS_FAKE_SENSE_H
#define CRESCENT_COGNITION_TESTS_FAKE_SENSE_H

#include <crescent/Message.h>
#include <crescent/Sense.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <utility>

namespace cognition_tests {

// One ordered log lets tests detect unexpected replies as well as extra commands.
class Trace {
    using Entry = std::variant<crescent::PerceptionPlan, std::uint64_t, crescent::Message>;
    std::mutex mutex_;
    std::condition_variable ready_;
    std::queue<Entry> entries_;

public:
    std::atomic<int> registrations{0};
    std::atomic<int> destroyed{0};
    std::atomic<bool> inCommand{false};
    std::atomic<bool> nestedDelivery{false};

    void record(Entry entry) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            entries_.push(std::move(entry));
        }
        ready_.notify_one();
    }

    template<class T>
    T take() {
        std::unique_lock<std::mutex> lock(mutex_);
        if (!ready_.wait_for(lock, std::chrono::seconds(2), [this] { return !entries_.empty(); })) {
            throw std::runtime_error("timed out waiting for command or message");
        }
        if (!std::holds_alternative<T>(entries_.front())) {
            throw std::runtime_error("unexpected command or message order");
        }
        auto value = std::get<T>(std::move(entries_.front()));
        entries_.pop();
        return value;
    }

    bool empty() {
        std::lock_guard<std::mutex> lock(mutex_);
        return entries_.empty();
    }
};

class FakeSense final : public crescent::Sense {
public:
    enum class Mode { Manual, Synchronous, FailRegistration };

    explicit FakeSense(Trace& trace, Mode mode = Mode::Manual) : trace_(trace), mode_(mode) {}
    ~FakeSense() override { ++trace_.destroyed; }

    void onEvent(std::function<void(crescent::SenseEvent)> handler) override {
        ++trace_.registrations;
        if (mode_ == Mode::FailRegistration) throw std::runtime_error("registration failed");
        handler_ = std::move(handler);
    }

    // Registered once before the factory returns. Manual injection never filters events.
    void emit(crescent::SenseEvent event) const { handler_(std::move(event)); }

    void apply(crescent::PerceptionPlan plan) override {
        trace_.inCommand = true;
        const auto key = plan.key;
        trace_.record(std::move(plan));
        if (mode_ == Mode::Synchronous) {
            lastKey_ = key;
            emit(crescent::PlanStatus{key, crescent::PlanState::Running, key.planRevision, {}});
        }
        trace_.inCommand = false;
    }

    void cancel(std::uint64_t id) override {
        trace_.inCommand = true;
        trace_.record(id);
        if (mode_ == Mode::Synchronous) {
            emit(crescent::PlanStatus{lastKey_, crescent::PlanState::Cancelled, 0, {}});
        }
        trace_.inCommand = false;
    }

private:
    Trace& trace_;
    Mode mode_;
    crescent::PlanKey lastKey_{};
    std::function<void(crescent::SenseEvent)> handler_;
};

}  // namespace cognition_tests

#endif  // CRESCENT_COGNITION_TESTS_FAKE_SENSE_H
