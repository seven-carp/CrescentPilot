#include <crescent/Cognition.h>
#include "FakeSense.h"
#include "Evaluate.h"

#include <atomic>
#include <chrono>
#include <future>
#include <iostream>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace crescent;
using namespace cognition_tests;
using namespace std::chrono_literals;

constexpr auto createText = "留意出口穿黄色外套的人";
constexpr auto reviseText = "他还拉着银色行李箱";
constexpr auto stopText = "不用了";

void require(bool ok, const char* reason) {
    if (!ok) throw std::runtime_error(reason);
}

struct Session {
    Trace trace;
    FakeSense* sense;
    std::unique_ptr<Cognition> agent;

    explicit Session(FakeSense::Mode mode = FakeSense::Mode::Manual) {
        auto source = std::make_unique<FakeSense>(trace, mode);
        sense = source.get();
        agent = Cognition::create(std::move(source));
        require(trace.registrations == 1, "expected one event registration");
        agent->onMessage([this](Message message) {
            if (trace.inCommand) trace.nestedDelivery = true;
            trace.record(std::move(message));
        });
    }

    void reply(const std::string& fragment) {
        const auto message = trace.take<Message>();
        require(message.kind == MessageKind::Reply && message.text.find(fragment) != std::string::npos,
                "unexpected reply");
    }

    void reminder() {
        const auto message = trace.take<Message>();
        require(message.kind == MessageKind::Reminder && message.text.find("模拟") != std::string::npos,
                "expected a simulated reminder");
    }

    // A harmless unsupported command must be processed after all earlier events.
    void drain() {
        agent->send("?");
        reply("支持的指令");
    }

    PlanKey start(bool confirm = true) {
        std::string input = " 　\t留意出口穿黄色外套的人　 。\n";
        agent->send(input);
        input.clear();
        const auto key = takeInitialPlan();
        if (confirm) running(key);
        return key;
    }

    PlanKey takeInitialPlan() {
        const auto plan = trace.take<PerceptionPlan>();
        const std::set<Fact> facts(plan.requiredFacts.begin(), plan.requiredFacts.end());
        require(plan.key.planId != 0 && plan.key.planRevision == 1 && plan.sourceId == "exit-a" &&
                facts == std::set<Fact>{Fact::YellowOuterwear}, "wrong initial plan");
        return plan.key;
    }

    PlanKey revise(PlanKey previous, bool confirm = true) {
        agent->send(reviseText);
        const auto plan = trace.take<PerceptionPlan>();
        const std::set<Fact> facts(plan.requiredFacts.begin(), plan.requiredFacts.end());
        require(plan.key.planId == previous.planId && plan.key.planRevision > previous.planRevision &&
                plan.sourceId == "exit-a" &&
                facts == std::set<Fact>{Fact::YellowOuterwear, Fact::PullsSilverSuitcase},
                "wrong revised plan");
        if (confirm) running(plan.key);
        return plan.key;
    }

    void running(PlanKey key) {
        sense->emit(PlanStatus{key, PlanState::Running, key.planRevision, {}});
        reply(key.planRevision == 1 ? "模拟观察已开始" : "已更新关注条件");
    }

    void sample(PlanKey key, std::string candidate, FactValue yellow = FactValue::Yes,
                FactValue pulls = FactValue::Yes) {
        sense->emit(Observation{key, std::move(candidate), yellow, pulls});
    }

    void expectCancel(PlanKey key) {
        require(trace.take<std::uint64_t>() == key.planId, "wrong cancellation id");
    }
};

void yellowOnly() {
    Session s;
    const auto key = s.start();
    s.sample(key, "A", FactValue::Yes, FactValue::Unknown);
    s.reminder();
    for (int repeat = 0; repeat < 2; ++repeat) {
        s.sample(key, "A", FactValue::Yes, FactValue::Unknown);
        s.drain();
    }
    s.sense->emit(PlanStatus{key, PlanState::Running, key.planRevision, {}});
    s.drain();
}

void revisionBeforeConfirmation() {
    Session s;
    const auto first = s.start(false);
    s.drain();
    const auto next = s.revise(first, false);
    s.sense->emit(PlanStatus{first, PlanState::Running, first.planRevision, {}});
    s.sample(first, "A");
    s.sense->emit(PlanStatus{next, PlanState::Running, first.planRevision, {}});
    s.sample(next, "A");
    s.drain();
    s.running(next);
    s.sample(first, "B");
    s.sample(next, "A", FactValue::Yes, FactValue::Unknown);
    s.drain();
    s.sample(next, "A");
    s.reminder();
    s.sample(next, "A");
    s.drain();
}

void deduplicateAcrossRevisions() {
    Session s;
    const auto first = s.start();
    s.sample(first, "A", FactValue::Yes, FactValue::No);
    s.reminder();
    const auto next = s.revise(first, false);
    s.sample(first, "B");
    s.drain();
    s.running(next);
    s.sample(next, "A");
    s.drain();
    s.sample(next, "B");
    s.reminder();
}

void evidence() {
    using V = FactValue;
    Session s;
    const auto key = s.revise(s.start());
    require(evaluate({key, "A", V::Unknown, V::No}, true) == V::No, "No must outweigh Unknown");
    require(evaluate({key, "A", V::Yes, V::Unknown}, true) == V::Unknown, "missing evidence");
    require(evaluate({key, "B", V::No, V::Yes}, true) == V::No, "negative clothing fact");
    require(evaluate({key, "C", V::Unknown, V::Yes}, true) == V::Unknown, "missing clothing fact");
    require(evaluate({key, "D", V::Yes, V::No}, true) == V::No, "negative suitcase fact");
    require(evaluate({key, "A", V::Yes, V::Yes}, true) == V::Yes, "complete match");
    require(evaluate({key, "A", V::Yes, V::No}, false) == V::Yes, "unrequested fact affected result");
    s.sample(key, "A", V::No, V::Unknown);
    s.sample(key, "A", V::Yes, V::Unknown);
    s.sample(key, "A", V::Unknown, V::Yes);
    s.sample(key, "A", V::Yes, V::No);
    s.sample(key, "B", V::No, V::Yes);
    s.sample(key, "C", V::Unknown, V::Yes);
    s.sample(key, "D", V::Yes, V::No);
    s.sample(key, "");
    s.drain();
    s.sample(key, "A");
    s.reminder();
}

void rejection() {
    Session s;
    const auto first = s.start();
    const auto next = s.revise(first, false);
    s.sense->emit(PlanStatus{next, PlanState::Rejected, first.planRevision, "unsupported fact"});
    s.expectCancel(first);
    s.reply("unsupported fact");
    s.sample(first, "B");
    s.sense->emit(PlanStatus{next, PlanState::Running, next.planRevision, {}});
    s.sample(next, "C");
    s.drain();
    const auto fresh = s.start(false);
    require(fresh.planId != first.planId, "rejected plan reused");
    s.sense->emit(PlanStatus{fresh, PlanState::Rejected, 0, "unavailable"});
    s.reply("unavailable");
    s.drain();
    s.agent.reset();
    require(s.trace.empty(), "cancelled a non-running rejected plan");
}

void stop() {
    for (bool before : {false, true}) {
        Session s;
        const auto key = s.start();
        if (before) {
            s.sample(key, "A");
            s.reminder();
        }
        s.agent->send(stopText);
        s.expectCancel(key);
        s.reply("已停止提醒");
        s.sample(key, "A");
        s.sample(key, "B");
        s.sense->emit(PlanStatus{key, PlanState::Running, key.planRevision, {}});
        s.sample(key, "C");
        s.agent->send(stopText);
        s.reply("没有活动");
        s.drain();
    }
}

void reopen() {
    Session s;
    const auto old = s.start();
    s.sample(old, "A");
    s.reminder();
    s.agent->send(stopText);
    s.agent->send(createText);
    s.expectCancel(old);
    s.reply("已停止提醒");
    const auto fresh = s.takeInitialPlan();
    require(fresh.planId != old.planId, "expected new plan");
    s.sense->emit(PlanStatus{old, PlanState::Cancelled, 0, {}});
    s.sense->emit(PlanStatus{old, PlanState::Running, old.planRevision, {}});
    s.sample(old, "B");
    s.drain();
    s.running(fresh);
    s.sample(old, "B");
    s.sense->emit(PlanStatus{old, PlanState::Rejected, 0, "late"});
    s.drain();
    s.sample(fresh, "A");
    s.reminder();
}

void inputsAndSynchronousEvents() {
    Session s(FakeSense::Mode::Synchronous);
    s.agent->send(reviseText);
    s.reply("请先创建");
    s.agent->send("留意出口穿黄色外套的人。。");
    s.reply("支持的指令");
    const auto first = s.start(false);
    s.reply("模拟观察已开始");
    const auto next = s.revise(first, false);
    s.reply("已更新关注条件");
    s.agent->send(createText);
    s.reply("已有关注");
    s.agent->send(reviseText);
    s.reply("已包含");
    s.sample(next, "B", FactValue::Yes, FactValue::No);
    s.drain();
    s.sample(next, "B");
    s.reminder();
    s.agent->send(stopText);
    s.expectCancel(next);
    s.reply("已停止提醒");
    s.drain();
    require(!s.trace.nestedDelivery, "delivered on the Sense command stack");
}

void lifetime() {
    try {
        Cognition::create(nullptr);
        throw std::runtime_error("accepted null Sense");
    } catch (const std::invalid_argument&) {}

    Trace trace;
    try {
        Cognition::create(std::make_unique<FakeSense>(trace, FakeSense::Mode::FailRegistration));
        throw std::runtime_error("registration failure lost");
    } catch (const std::runtime_error& error) {
        require(std::string(error.what()) == "registration failed", "registration error changed");
    }
    require(trace.destroyed == 1 && trace.registrations == 1, "failed factory leaked Sense");
    Session idle;
    idle.agent.reset();
    require(idle.trace.destroyed == 1 && idle.trace.empty(), "idle teardown");
    Session pending;
    const auto key = pending.revise(pending.start(false), false);
    pending.agent.reset();
    pending.expectCancel(key);
    require(pending.trace.destroyed == 1 && pending.trace.empty(), "pending teardown");
}

void callbackLifetime() {
    Trace trace;
    std::promise<void> entered, release, closing;
    auto gate = release.get_future();
    std::atomic<bool> left{false};
    auto agent = Cognition::create(std::make_unique<FakeSense>(trace, FakeSense::Mode::Synchronous));
    agent->onMessage([&](Message) {
        entered.set_value();
        left = gate.wait_for(2s) == std::future_status::ready;
    });
    agent->send(createText);
    const auto key = trace.take<PerceptionPlan>().key;
    require(entered.get_future().wait_for(2s) == std::future_status::ready, "callback did not enter");
    auto teardown = std::async(std::launch::async, [&] {
        closing.set_value();
        agent.reset();
        return left.load();
    });
    const auto started = closing.get_future().wait_for(2s);
    release.set_value();
    require(started == std::future_status::ready && teardown.wait_for(2s) == std::future_status::ready,
            "teardown stalled");
    require(teardown.get(), "destroyed before callback exit");
    require(trace.take<std::uint64_t>() == key.planId && trace.empty() && trace.destroyed == 1,
            "late callback or incomplete release");

    Trace failed;
    std::atomic<int> calls{0};
    auto other = Cognition::create(std::make_unique<FakeSense>(failed, FakeSense::Mode::Synchronous));
    other->onMessage([&](Message) {
        ++calls;
        throw std::runtime_error("intentional receiver failure");
    });
    other->send(createText);
    const auto active = failed.take<PerceptionPlan>().key;
    require(failed.take<std::uint64_t>() == active.planId, "receiver failure left plan active");
    other.reset();
    require(calls == 1 && failed.destroyed == 1 && failed.empty(), "retried failed receiver");
}
}  // namespace

int runCognitionTests() {
    const struct { const char* name; void (*run)(); } cases[] = {
        {"yellow only", yellowOnly}, {"revision before confirmation", revisionBeforeConfirmation},
        {"deduplication", deduplicateAcrossRevisions}, {"evidence", evidence},
        {"rejection", rejection}, {"stop", stop}, {"reopen", reopen},
        {"inputs and synchronous events", inputsAndSynchronousEvents},
        {"lifetime", lifetime}, {"callback lifetime", callbackLifetime}
    };
    for (const auto& test : cases) {
        try {
            test.run();
        } catch (const std::exception& error) {
            std::cerr << test.name << ": " << error.what() << '\n';
            return 1;
        }
    }
    return 0;
}
