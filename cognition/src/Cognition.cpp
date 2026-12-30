#include <crescent/Cognition.h>
#include <crescent/Sense.h>
#include "Evaluate.h"

#include <condition_variable>
#include <cstdio>
#include <exception>
#include <mutex>
#include <optional>
#include <queue>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <unordered_set>
#include <utility>

namespace crescent {
namespace {

std::string_view trim(std::string_view text) {
    constexpr std::string_view spaces = " \t\n\r\f\v";
    constexpr std::string_view wideSpace = "　";
    while (!text.empty()) {
        if (spaces.find(text.front()) != spaces.npos) text.remove_prefix(1);
        else if (text.substr(0, wideSpace.size()) == wideSpace) text.remove_prefix(wideSpace.size());
        else break;
    }
    while (!text.empty()) {
        if (spaces.find(text.back()) != spaces.npos) text.remove_suffix(1);
        else if (text.size() >= wideSpace.size() && text.substr(text.size() - wideSpace.size()) == wideSpace) {
            text.remove_suffix(wideSpace.size());
        } else break;
    }
    return text;
}

std::string_view normalize(std::string_view text) {
    text = trim(text);
    constexpr std::string_view period = "。";
    if (text.size() >= period.size() && text.substr(text.size() - period.size()) == period) {
        text.remove_suffix(period.size());
        text = trim(text);
    }
    return text;
}

bool sameKey(PlanKey a, PlanKey b) {
    return a.planId == b.planId && a.planRevision == b.planRevision;
}

struct Task {
    std::uint64_t taskId;
    std::uint64_t revision = 1;
    bool requireSuitcase = false;
    PlanKey desiredKey;
    std::optional<PlanKey> runningKey;
    std::unordered_set<std::string> notified;

    Task(std::uint64_t id, std::uint64_t planId) : taskId(id), desiredKey{planId, 1} {}
};

class CognitionImpl final : public Cognition {
public:
    explicit CognitionImpl(std::unique_ptr<Sense> sense) : sense_(std::move(sense)) {
        // Even a synchronous event must wait for the current command to return.
        sense_->onEvent([this](SenseEvent event) { enqueue(std::move(event)); });
        worker_ = std::thread([this] { run(); });
    }

    ~CognitionImpl() override {
        close();
        worker_.join();
    }

    void onMessage(std::function<void(Message)> handler) override {
        if (!handler) throw std::invalid_argument("Empty message handler");
        if (handler_) throw std::logic_error("Message handler already registered");
        handler_ = std::move(handler);
    }

    void send(std::string text) override {
        if (!handler_) throw std::logic_error("Register a message handler before sending");
        if (!enqueue(std::move(text))) throw std::logic_error("Cognition has stopped");
    }

private:
    using Event = std::variant<std::string, SenseEvent>;

    bool enqueue(Event event) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (closing_) return false;
            events_.push(std::move(event));
        }
        ready_.notify_one();
        return true;
    }

    void close() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            closing_ = true;
        }
        ready_.notify_one();
    }

    void run() noexcept {
        try {
            for (;;) {
                std::unique_lock<std::mutex> lock(mutex_);
                ready_.wait(lock, [this] { return closing_ || !events_.empty(); });
                if (closing_) break;
                auto event = std::move(events_.front());
                events_.pop();
                lock.unlock();
                if (auto* text = std::get_if<std::string>(&event)) {
                    command(normalize(*text));
                } else {
                    std::visit([this](const auto& value) { receive(value); }, std::get<SenseEvent>(event));
                }
            }
        } catch (const std::exception& error) {
            close();
            std::fprintf(stderr, "Cognition stopped: %s\n", error.what());
        } catch (...) {
            close();
            std::fputs("Cognition stopped: unknown exception\n", stderr);
        }

        // Keep the inbox alive until the event source has drained its callbacks.
        try {
            if (task_) terminateTask(true);
        } catch (const std::exception& error) {
            std::fprintf(stderr, "Cognition cancellation failed: %s\n", error.what());
        } catch (...) {
            std::fputs("Cognition cancellation failed: unknown exception\n", stderr);
        }
        sense_.reset();
    }

    void deliver(Message message) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (closing_) return;
        }
        handler_(std::move(message));
    }

    void reply(std::string text) { deliver({MessageKind::Reply, std::move(text)}); }

    void command(std::string_view text) {
        if (text == "留意出口穿黄色外套的人") {
            if (task_) {
                reply("已有关注任务，无需重复创建");
                return;
            }
            task_.emplace(nextTaskId_++, nextPlanId_++);
            submitPlan();
        } else if (text == "他还拉着银色行李箱") {
            if (!task_) {
                reply("请先创建关注任务");
                return;
            }
            if (task_->requireSuitcase) {
                reply("已包含银色行李箱条件");
                return;
            }
            ++task_->revision;
            task_->requireSuitcase = true;
            ++task_->desiredKey.planRevision;
            task_->runningKey.reset();
            submitPlan();
        } else if (text == "不用了") {
            if (!task_) {
                reply("当前没有活动的提醒");
                return;
            }
            terminateTask(true);
            reply("已停止提醒");
        } else {
            reply("支持的指令：留意出口穿黄色外套的人、他还拉着银色行李箱、不用了");
        }
    }

    void submitPlan() {
        PerceptionPlan plan{task_->desiredKey, "exit-a", {Fact::YellowOuterwear}};
        if (task_->requireSuitcase) plan.requiredFacts.push_back(Fact::PullsSilverSuitcase);
        sense_->apply(std::move(plan));
    }

    void terminateTask(bool cancelPlan) {
        const auto id = task_->desiredKey.planId;
        task_.reset();
        if (cancelPlan) sense_->cancel(id);
    }

    void receive(const PlanStatus& status) {
        if (!task_ || !sameKey(status.key, task_->desiredKey)) return;
        switch (status.state) {
        case PlanState::Running:
            if (status.runningRevision != status.key.planRevision || task_->runningKey) return;
            task_->runningKey = status.key;
            reply(task_->requireSuitcase ? "已更新关注条件" : "模拟观察已开始");
            break;
        case PlanState::Rejected:
            // A failed revision may leave the less restrictive plan running.
            terminateTask(status.runningRevision != 0);
            reply("模拟观察失败：" + status.reason);
            break;
        case PlanState::Cancelled:
            task_.reset();
            break;
        }
    }

    void receive(const Observation& observation) {
        if (!task_ || !task_->runningKey || observation.candidateRef.empty()) return;
        if (!sameKey(observation.key, task_->desiredKey) ||
            !sameKey(observation.key, *task_->runningKey)) return;
        if (evaluate(observation, task_->requireSuitcase) != FactValue::Yes) return;
        if (!task_->notified.insert(observation.candidateRef).second) return;
        deliver({MessageKind::Reminder, task_->requireSuitcase
            ? "模拟提醒：出口发现穿黄色外套、拉着银色行李箱的人"
            : "模拟提醒：出口发现穿黄色外套的人"});
    }

    std::mutex mutex_;
    std::condition_variable ready_;
    std::queue<Event> events_;
    bool closing_ = false;
    std::function<void(Message)> handler_;

    // Only the worker mutates the task and its binding to the perception plan.
    std::optional<Task> task_;
    std::uint64_t nextTaskId_ = 1;
    std::uint64_t nextPlanId_ = 1;
    std::unique_ptr<Sense> sense_;
    std::thread worker_;
};

}  // namespace

std::unique_ptr<Cognition> Cognition::create(std::unique_ptr<Sense> sense) {
    if (!sense) throw std::invalid_argument("Cognition requires a Sense instance");
    return std::make_unique<CognitionImpl>(std::move(sense));
}

}  // namespace crescent
