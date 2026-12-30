#include "ProductCases.h"

#include <condition_variable>
#include <mutex>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace acceptance {
namespace {
using namespace std::chrono;
using namespace std::chrono_literals;
using crescent::Message;
using crescent::MessageKind;

constexpr auto start = "留意出口穿黄色外套的人";
constexpr auto update = "他还拉着银色行李箱";
constexpr auto started = "模拟观察已开始";
constexpr auto yellow = "模拟提醒：出口发现穿黄色外套的人";
constexpr auto both = "模拟提醒：出口发现穿黄色外套、拉着银色行李箱的人";
constexpr auto help = "支持的指令：留意出口穿黄色外套的人、他还拉着银色行李箱、不用了";

struct Delivery {
    milliseconds elapsed;
    Message message;
};

class Session {
public:
    explicit Session(Product product, AdvanceTo advance = {})
        : advance_(std::move(advance)), product_(std::move(product)) {
        if (!product_) throw std::runtime_error("null product");
        product_->onMessage([this](Message message) {
            std::lock_guard<std::mutex> lock(mutex_);
            auto elapsed = advance_ ? duration_cast<milliseconds>(step_)
                                    : duration_cast<milliseconds>(steady_clock::now() - created_);
            deliveries_.push_back({elapsed, std::move(message)});
            ready_.notify_one();
        });
    }

    void command(const char* text, const char* reply) {
        product_->send(text);
        expect(MessageKind::Reply, reply);
    }

    void at(seconds time, const char* reminder = nullptr) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            step_ = time;
        }
        advance_(time);
        // Wait for the proactive delivery before sending anything else. The reply
        // then bounds the queue so an extra or unexpected reminder fails this step.
        if (reminder) expect(MessageKind::Reminder, reminder);
        command("?", help);
    }

    void close() {
        product_.reset();
        if (next_ != deliveries_.size()) throw std::runtime_error("unexpected trailing message");
    }

private:
    void expect(MessageKind kind, const char* text) {
        std::unique_lock<std::mutex> lock(mutex_);
        if (!ready_.wait_for(lock, 3s, [&] { return next_ < deliveries_.size(); }))
            throw std::runtime_error(std::string("timeout waiting for ") + text);
        const auto& event = deliveries_[next_++];
        if (event.message.kind != kind || event.message.text != text || (advance_ && event.elapsed != step_)) {
            throw std::runtime_error("message #" + std::to_string(next_) + " at " +
                std::to_string(event.elapsed.count()) + "ms: expected " + text + ", received " + event.message.text);
        }
    }

    std::mutex mutex_;
    std::condition_variable ready_;
    std::vector<Delivery> deliveries_;
    std::size_t next_ = 0;
    const steady_clock::time_point created_ = steady_clock::now();
    seconds step_{0};
    const AdvanceTo advance_;
    Product product_;  // Destroy first on exceptional exits, while the inbox is still alive.
};
}  // namespace

void commands(Product product) {
    Session s(std::move(product));
    s.command(update, "请先创建关注任务");
    s.command("其他输入", help);
    s.command(start, started);
    s.command(start, "已有关注任务，无需重复创建");
    s.command(update, "已更新关注条件");
    s.command(update, "已包含银色行李箱条件");
    s.command("不用了", "已停止提醒");
    s.command("不用了", "当前没有活动的提醒");
    s.command(start, started);
    s.close();
}

void yellowOnly(Product product, AdvanceTo advance) {
    Session s(std::move(product), std::move(advance));
    s.command(start, started);
    s.at(5s, yellow);
    s.at(10s);
    s.at(11s);
    s.close();
}

void withSuitcase(Product product, AdvanceTo advance) {
    Session s(std::move(product), std::move(advance));
    s.command(start, started);
    s.at(4s);
    s.command(update, "已更新关注条件");
    s.at(5s);
    s.at(10s, both);
    s.at(11s);
    s.close();
}

void stopAndReopen(Product product, AdvanceTo advance) {
    Session s(std::move(product), std::move(advance));
    s.command(start, started);
    s.at(5s, yellow);
    s.command("不用了", "已停止提醒");
    s.at(11s);
    s.command(start, started);
    s.at(16s, yellow);
    s.command("不用了", "已停止提醒");
    // Also stop before the first match, when deduplication cannot mask a stale reminder.
    s.command(start, started);
    s.command("不用了", "已停止提醒");
    s.at(27s);
    s.close();
}
}  // namespace acceptance
