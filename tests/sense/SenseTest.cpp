#include "SenseTest.h"

#include <iostream>

namespace {
using namespace sense_tests;

constexpr auto rejected = PlanState::Rejected;
constexpr auto unknown = static_cast<Fact>(99);

void validPlans() {
    for (auto request : {plan(), plan(1, {suitcase}), plan(1, {yellow, suitcase})}) {
        Session s;
        s.install(request);
        s.at(4s);
        s.at(5s);
        s.sample(1, request.requiredFacts.front() == yellow ? Y : U);
        s.events.empty();
    }
}

void invalidPlans() {
    for (auto request : {plan(1, {yellow}, 0), plan(0), PerceptionPlan{{7, 1}, "exit-b", {yellow}},
                         plan(1, {}), plan(1, {yellow, unknown})}) {
        Session s;
        s.source->apply(request);
        s.drain();
        s.status(rejected, request.key.planId, request.key.planRevision, 0);
        s.at(11s);
        s.events.empty();
    }
}

void busy() {
    Session s;
    s.install();
    s.at(4s);
    s.source->apply(plan(1, {suitcase}, 8));
    s.drain();
    s.status(rejected, 8, 1, 0);
    s.at(5s);
    s.sample(1);
    s.events.empty();
}

void replaceFacts() {
    Session s;
    s.install();
    s.at(4s);
    s.install(plan(3, {suitcase}));
    s.at(5s);
    s.sample(3, U, U);
    s.events.empty();
}

void equivalent() {
    Session s;
    s.install(plan(2, {yellow, suitcase}));
    s.at(5s);
    s.sample(2);
    s.install(plan(2, {suitcase, yellow, suitcase}));
    for (auto time : {10s, 11s}) {
        s.at(time);
        s.sample(2, Y, Y);
    }
    s.events.empty();
}

void conflictingRevisions() {
    Session s;
    s.install(plan(2));
    s.source->apply(plan(2, {suitcase}));
    s.source->apply(plan());
    s.drain();
    s.status(rejected, 7, 2, 2);
    s.status(rejected, 7, 1, 2);
    s.at(5s);
    s.sample(2);
    s.events.empty();
}

void failedUpdate() {
    Session s;
    s.install();
    s.at(4s);
    s.source->apply({{7, 2}, "exit-b", {yellow}});
    s.source->apply(plan(2, {suitcase, unknown}));
    s.drain();
    s.status(rejected, 7, 2, 1);
    s.status(rejected, 7, 2, 1);
    s.at(5s);
    s.sample(1);
    s.events.empty();
}

void orderedUpdates() {
    Session s;
    s.source->apply(plan());
    s.source->apply(plan(2));
    s.drain();
    s.running(1);
    s.running(2);
    s.at(5s);
    s.sample(2);
    s.events.empty();
}

void yellowOnly() {
    Session s;
    s.at(20s);
    s.events.empty();
    s.install();
    s.at(24s);
    for (auto t : {25s, 30s, 31s}) {
        s.at(t);
        s.sample(1);
    }
    s.events.empty();
}

void updateAtFour() {
    Session s;
    s.install();
    s.at(4s);
    s.install(plan(2, {yellow, suitcase}));
    s.at(5s);
    s.sample(2);
    s.at(9s);
    s.at(10s);
    s.sample(2, Y, Y);
    s.at(11s);
    s.sample(2, Y, Y);
    s.events.empty();
}

void suitcaseOnly() {
    Session s;
    s.install(plan(1, {suitcase}));
    for (auto t : {5s, 10s, 11s}) {
        s.at(t);
        s.sample(1, U, t == 5s ? U : Y);
    }
    s.events.empty();
}

void afterSnapshot() {
    Session s(2);
    s.install();
    s.tick(5s);
    s.waitForCallback();
    s.source->apply(plan(2, {yellow, suitcase}));
    s.source->apply(plan(2, {suitcase, yellow}));
    s.release.set_value();
    s.drain();
    s.sample(1);
    s.running(2);
    s.running(2);
    s.at(10s);
    s.sample(2, Y, Y);
    s.at(11s);
    s.sample(2, Y, Y);
    s.events.empty();
}

void beforeSnapshot() {
    Session s(1);
    s.source->apply(plan());
    s.waitForCallback();
    s.tick(5s);
    s.source->apply(plan(2, {suitcase}));
    s.release.set_value();
    s.drain();
    s.running(1);
    s.running(2);
    s.sample(2, U, U);
    s.events.empty();
}

void catchUp() {
    Session s;
    s.install(plan(1, {yellow, suitcase}));
    s.at(12s);
    s.sample(1);
    s.sample(1, Y, Y);
    s.sample(1, Y, Y);
    s.at(24s);
    s.events.empty();
}

void exhausted() {
    Session s;
    s.install();
    s.at(11s);
    for (int i = 0; i < 3; ++i) s.sample(1);
    s.install();
    s.install(plan(2));
    s.source->apply(plan(1, {yellow}, 8));
    s.drain();
    s.status(rejected, 8, 1, 0);
    s.at(22s);
    s.events.empty();
}

void cancelAfterTen() {
    Session s;
    s.install();
    s.install(plan(2));
    s.at(10s);
    s.sample(2);
    s.sample(2);
    s.source->cancel(7);
    s.drain();
    s.cancelled(2);
    s.at(11s);
    s.events.empty();
}

void repeatCancel() {
    Session s;
    s.install();
    s.source->cancel(7);
    s.drain();
    auto first = s.cancelled(1);
    s.source->cancel(7);
    s.source->apply(plan(3));
    s.drain();
    require(s.cancelled(1).reason == first.reason, "cancel receipt changed");
    s.status(rejected, 7, 3, 0);
    s.at(11s);
    s.events.empty();
}

void cancelFirst() {
    Session s;
    s.source->cancel(7);
    s.source->apply(plan());
    s.drain();
    s.cancelled(0);
    s.status(rejected, 7, 1, 0);
    s.at(7s);
    s.install(plan(1, {yellow}, 8));
    s.at(11s);
    s.at(12s);
    s.sample(1, Y, U, 8);
    s.events.empty();
}

void reopen() {
    Session s;
    s.install();
    s.source->cancel(7);
    s.source->apply(plan(1, {yellow}, 8));
    s.source->cancel(7);
    s.drain();
    auto first = s.cancelled(1);
    s.running(1, 8);
    require(s.cancelled(1).reason == first.reason, "old receipt changed");
    s.at(5s);
    s.sample(1, Y, U, 8);
    s.events.empty();
}

void cancelBeforeSnapshot() {
    Session s(1);
    s.source->apply(plan());
    s.waitForCallback();
    s.tick(5s);
    s.source->cancel(7);
    s.release.set_value();
    s.drain();
    s.running(1);
    s.cancelled(1);
    s.at(11s);
    s.events.empty();
}

void cancelInFlight() {
    Session s(2);
    s.install();
    // All three steps are due, but only the first snapshot has been taken.
    s.tick(11s);
    s.waitForCallback();
    s.source->cancel(7);
    s.release.set_value();
    s.drain();
    s.sample(1);
    s.cancelled(1);
    s.events.empty();
}

void idleFactory() {
    Events events;
    auto a = Sense::create();
    auto b = Sense::create();
    require(a && b && a.get() != b.get(), "independent instances required");
    auto collect = [&](SenseEvent event) { events.push(std::move(event)); };
    a->onEvent(collect);
    b->onEvent(collect);
    a.reset();
    b.reset();
    events.empty();
}

void serialDelivery() {
    Session s(1);
    auto request = plan();
    s.source->apply(request);
    s.waitForCallback();
    request.key.planRevision = 2;
    s.source->apply(request);
    require(s.inFlight == 1 && s.deliveries == 1, "submission waited for or overlapped callback");
    s.release.set_value();
    s.drain();
    s.running(1);
    s.running(2);
    s.at(5s);
    s.sample(2);
    s.events.empty();
}

void closeWaiting() {
    Session s;
    s.install();
    s.source.reset();
    require(s.released == 1 && s.deliveries == 1, "incorrect receiver lifetime");
    s.events.empty();
}

void closeInFlight() {
    Session s(1);
    s.source->apply(plan());
    s.waitForCallback();
    s.tick(12s);
    auto closing = std::async(std::launch::async, [source = std::move(s.source)]() mutable {
        source.reset();
    });
    s.waitForClose();
    const bool blocked = closing.wait_for(0s) != std::future_status::ready &&
                         s.inFlight == 1 && s.released == 0;
    s.release.set_value();
    require(closing.wait_for(3s) == std::future_status::ready, "destructor did not finish");
    closing.get();
    require(blocked && !s.expired && s.inFlight == 0 && s.released == 1,
            "destructor did not wait for receiver");
    s.running(1);
    s.events.empty();
}

void startFailure() {
    struct StartError { int site; };
    auto schedule = std::make_shared<detail::Schedule>();
    std::weak_ptr<detail::Schedule> resource = schedule;
    try {
        auto unexpected = detail::makeScriptedSense(std::move(schedule),
            [](std::function<void()>) -> std::thread { throw StartError{42}; });
        throw std::runtime_error("start failure suppressed");
    } catch (const StartError& error) {
        require(error.site == 42 && resource.expired(), "start failure cleanup");
    } catch (...) {
        throw std::runtime_error("start exception changed");
    }
}

void receiverFailure() {
    Session s(1, true);
    s.source->apply(plan());
    s.waitForCallback();
    s.source->apply(plan(2));
    s.release.set_value();
    s.waitForClose();
    s.source.reset();
    require(!s.expired && s.released == 1 && s.deliveries == 1, "receiver retried or leaked");
    s.running(1);
    s.events.empty();
}
}  // namespace

int runSenseTests() {
    const struct { const char* name; void (*run)(); } cases[] = {
        {"validPlans", validPlans}, {"invalidPlans", invalidPlans}, {"busy", busy},
        {"replaceFacts", replaceFacts}, {"equivalent", equivalent},
        {"conflictingRevisions", conflictingRevisions}, {"failedUpdate", failedUpdate},
        {"orderedUpdates", orderedUpdates}, {"yellowOnly", yellowOnly},
        {"updateAtFour", updateAtFour}, {"suitcaseOnly", suitcaseOnly},
        {"afterSnapshot", afterSnapshot}, {"beforeSnapshot", beforeSnapshot},
        {"catchUp", catchUp}, {"exhausted", exhausted}, {"cancelAfterTen", cancelAfterTen},
        {"repeatCancel", repeatCancel}, {"cancelFirst", cancelFirst}, {"reopen", reopen},
        {"cancelBeforeSnapshot", cancelBeforeSnapshot}, {"cancelInFlight", cancelInFlight},
        {"idleFactory", idleFactory}, {"serialDelivery", serialDelivery},
        {"closeWaiting", closeWaiting}, {"closeInFlight", closeInFlight},
        {"startFailure", startFailure}, {"receiverFailure", receiverFailure},
    };
    int failures = 0;
    for (const auto& test : cases) {
        try {
            test.run();
        } catch (const std::exception& error) {
            std::cerr << "sense_tests: " << test.name << ": " << error.what() << '\n';
            ++failures;
        }
    }
    return failures ? 1 : 0;
}
