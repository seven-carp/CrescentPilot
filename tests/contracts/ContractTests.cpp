#include <crescent/Cognition.h>
#include <crescent/Sense.h>
#include "../../crescent/src/DefaultAssembly.h"

#include <iostream>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace {
using namespace crescent;

enum class Failure { None, SenseFactory, Injection };
struct Record {
    Failure failure = Failure::None;
    Sense* created = nullptr;
    Cognition* returned = nullptr;
    int senseCalls = 0;
    int injectionCalls = 0;
    int senseOperations = 0;
    int registrations = 0;
    int senseDestroyed = 0;
    int cognitionDestroyed = 0;
    std::vector<std::string> inputs;
};

// Test-only factories have no context parameter. Cases run serially.
Record record;

struct RecordingSense final : Sense {
    ~RecordingSense() override { ++record.senseDestroyed; }
    void onEvent(std::function<void(SenseEvent)>) override { ++record.senseOperations; }
    void apply(PerceptionPlan) override { ++record.senseOperations; }
    void cancel(std::uint64_t) override { ++record.senseOperations; }
};

class RecordingCognition final : public Cognition {
public:
    explicit RecordingCognition(std::unique_ptr<Sense> sense) : sense_(std::move(sense)) {}
    ~RecordingCognition() override { ++record.cognitionDestroyed; }
    void onMessage(std::function<void(Message)> handler) override {
        ++record.registrations;
        handler_ = std::move(handler);
    }
    void send(std::string text) override {
        record.inputs.push_back(std::move(text));
        handler_({MessageKind::Reply, "test reply"});
    }

private:
    std::unique_ptr<Sense> sense_;
    std::function<void(Message)> handler_;
};

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void checkSignatures() {
    using Default = std::unique_ptr<Cognition> (*)();
    using Inject = std::unique_ptr<Cognition> (*)(std::unique_ptr<Sense>);
    static_assert(std::is_same_v<decltype(static_cast<Default>(&Cognition::create)), Default>);
    static_assert(std::is_same_v<decltype(static_cast<Inject>(&Cognition::create)), Inject>);
    static_assert(std::is_same_v<decltype(&Sense::create), std::unique_ptr<Sense> (*)()>);
    static_assert(std::is_same_v<decltype(&Cognition::onMessage),
                                 void (Cognition::*)(std::function<void(Message)>)>);
    static_assert(std::is_same_v<decltype(&Cognition::send), void (Cognition::*)(std::string)>);
    static_assert(std::is_same_v<decltype(&Sense::onEvent),
                                 void (Sense::*)(std::function<void(SenseEvent)>)>);
    static_assert(std::is_same_v<decltype(&Sense::apply), void (Sense::*)(PerceptionPlan)>);
    static_assert(std::is_same_v<decltype(&Sense::cancel), void (Sense::*)(std::uint64_t)>);
    static_assert(std::is_abstract_v<Cognition> && std::is_abstract_v<Sense>);
    static_assert(std::has_virtual_destructor_v<Cognition> && std::is_destructible_v<Cognition>);
    static_assert(std::has_virtual_destructor_v<Sense> && std::is_destructible_v<Sense>);

    // Omitting any single method must leave the implementation abstract.
    struct NoSend : Cognition { void onMessage(std::function<void(Message)>) override {} };
    struct NoReceiver : Cognition { void send(std::string) override {} };
    struct NoEvents : Sense {
        void apply(PerceptionPlan) override {}
        void cancel(std::uint64_t) override {}
    };
    struct NoApply : Sense {
        void onEvent(std::function<void(SenseEvent)>) override {}
        void cancel(std::uint64_t) override {}
    };
    struct NoCancel : Sense {
        void onEvent(std::function<void(SenseEvent)>) override {}
        void apply(PerceptionPlan) override {}
    };
    static_assert(std::is_abstract_v<NoSend> && std::is_abstract_v<NoReceiver>);
    static_assert(std::is_abstract_v<NoEvents> && std::is_abstract_v<NoApply> &&
                  std::is_abstract_v<NoCancel>);
}

void checkData() {
    static_assert(std::is_aggregate_v<Message> && std::is_aggregate_v<PlanKey> &&
                  std::is_aggregate_v<PerceptionPlan> && std::is_aggregate_v<PlanStatus> &&
                  std::is_aggregate_v<Observation>);
    static_assert(std::is_same_v<SenseEvent, std::variant<PlanStatus, Observation>>);
    static_assert(MessageKind::Reply != MessageKind::Reminder &&
                  Fact::YellowOuterwear != Fact::PullsSilverSuitcase);
    static_assert(FactValue::Unknown != FactValue::No && FactValue::No != FactValue::Yes &&
                  FactValue::Yes != FactValue::Unknown);
    static_assert(PlanState::Running != PlanState::Rejected && PlanState::Rejected != PlanState::Cancelled &&
                  PlanState::Cancelled != PlanState::Running);

    // Structured bindings pin aggregate arity; named reads catch swapped like-typed fields.
    Message message{MessageKind::Reminder, "sample"};
    PerceptionPlan plan{{7, 2}, "exit-a", {Fact::YellowOuterwear, Fact::PullsSilverSuitcase}};
    SenseEvent status = PlanStatus{plan.key, PlanState::Running, 2, ""};
    SenseEvent sample = Observation{plan.key, "A", FactValue::Yes, FactValue::Unknown};
    auto& [kind, text] = message;
    auto& [key, source, facts] = plan;
    auto& [id, revision] = key;
    auto& [statusKey, state, running, reason] = std::get<PlanStatus>(status);
    auto& [sampleKey, candidate, yellow, pulls] = std::get<Observation>(sample);
    static_assert(std::is_same_v<decltype(kind), crescent::MessageKind> &&
                  std::is_same_v<decltype(text), std::string>);
    static_assert(std::is_same_v<decltype(id), std::uint64_t> &&
                  std::is_same_v<decltype(revision), std::uint64_t>);
    static_assert(std::is_same_v<decltype(key), PlanKey> && std::is_same_v<decltype(source), std::string> &&
                  std::is_same_v<decltype(facts), std::vector<Fact>>);
    static_assert(std::is_same_v<decltype(statusKey), PlanKey> &&
                  std::is_same_v<decltype(state), crescent::PlanState> &&
                  std::is_same_v<decltype(running), std::uint64_t> && std::is_same_v<decltype(reason), std::string>);
    static_assert(std::is_same_v<decltype(sampleKey), PlanKey> && std::is_same_v<decltype(candidate), std::string> &&
                  std::is_same_v<decltype(yellow), crescent::FactValue> &&
                  std::is_same_v<decltype(pulls), crescent::FactValue>);
    require(message.kind == MessageKind::Reminder && message.text == "sample", "message fields");
    require(plan.key.planId == 7 && plan.key.planRevision == 2 && plan.sourceId == "exit-a" &&
            plan.requiredFacts == std::vector<Fact>{Fact::YellowOuterwear, Fact::PullsSilverSuitcase}, "plan fields");
    const auto& s = std::get<PlanStatus>(status);
    require(s.key.planId == 7 && s.key.planRevision == 2 && s.state == PlanState::Running &&
            s.runningRevision == 2 && s.reason.empty(), "status fields");
    const auto& o = std::get<Observation>(sample);
    require(o.key.planId == 7 && o.key.planRevision == 2 && o.candidateRef == "A" &&
            o.yellow == FactValue::Yes && o.pullsSilver == FactValue::Unknown, "observation fields");
}

struct InitError : std::runtime_error {
    explicit InitError(Failure site) : std::runtime_error("initialization failed"), site(site) {}
    Failure site;
};

std::unique_ptr<Sense> makeRecordingSense() {
    ++record.senseCalls;
    auto sense = std::make_unique<RecordingSense>();
    record.created = sense.get();
    if (record.failure == Failure::SenseFactory) throw InitError(record.failure);
    return sense;
}

std::unique_ptr<Cognition> makeRecordingCognition(std::unique_ptr<Sense> sense) {
    ++record.injectionCalls;
    require(sense && sense.get() == record.created, "Sense identity changed");
    auto cognition = std::make_unique<RecordingCognition>(std::move(sense));
    if (record.failure == Failure::Injection) throw InitError(record.failure);
    record.returned = cognition.get();
    return cognition;
}

}  // namespace

#ifdef CRESCENT_CONTRACTS_ONLY
namespace crescent {
std::unique_ptr<Sense> Sense::create() { return makeRecordingSense(); }
std::unique_ptr<Cognition> Cognition::create(std::unique_ptr<Sense> sense) {
    return makeRecordingCognition(std::move(sense));
}
}  // namespace crescent
#endif

namespace {
std::unique_ptr<Cognition> recordingAssembly() {
#ifdef CRESCENT_CONTRACTS_ONLY
    return Cognition::create();
#else
    return detail::assemble(makeRecordingSense, makeRecordingCognition);
#endif
}

#ifndef CRESCENT_CONTRACTS_ONLY
void checkDefaultFactory() {
    record = {};
    auto real = Cognition::create();
    require(real && !record.senseCalls && !record.injectionCalls, "expected production factories");
    real.reset();

    auto cognition = detail::assemble(makeRecordingSense, Cognition::create);
    require(cognition && record.senseCalls == 1 && record.senseOperations == 1 &&
            record.senseDestroyed == 0, "Cognition did not initialize Sense");
    cognition.reset();
    require(record.senseDestroyed == 1, "Cognition leaked Sense");
}
#endif

// Assembly must transfer the original instance without issuing commands or registering callbacks.
void checkAssembly() {
    record = {};
    auto cognition = recordingAssembly();
    require(cognition && cognition.get() == record.returned, "Cognition identity changed");
    require(record.senseCalls == 1 && record.injectionCalls == 1, "factory counts");
    require(record.senseDestroyed == 0 && record.cognitionDestroyed == 0, "premature release");
    cognition.reset();
    require(record.senseDestroyed == 1 && record.cognitionDestroyed == 1, "release counts");
    require(record.senseOperations == 0 && record.registrations == 0 && record.inputs.empty(),
            "unexpected assembly side effect");
}

void checkRoundTrip() {
    record = {};
    std::vector<Message> received;
    auto cognition = recordingAssembly();
    require(cognition != nullptr, "missing instance");
    cognition->onMessage([&](Message message) { received.push_back(std::move(message)); });
    cognition->send(" test input ");
    require(record.registrations == 1 && record.inputs == std::vector<std::string>{" test input "},
            "input or registration changed");
    require(received.size() == 1 && received.front().kind == MessageKind::Reply &&
            received.front().text == "test reply", "reply changed");
}

// By the time the caller catches the error, all partially built objects must be gone.
void checkFailure(Failure site) {
    record = {};
    record.failure = site;
    try {
        auto unexpected = recordingAssembly();
        throw std::runtime_error("factory failure suppressed");
    } catch (const InitError& error) {
        require(error.site == site, "wrong factory error");
        const int injected = site == Failure::Injection ? 1 : 0;
        require(record.senseCalls == 1 && record.injectionCalls == injected, "wrong failure path");
        require(record.senseDestroyed == 1 && record.cognitionDestroyed == injected, "partial cleanup");
        require(record.returned == nullptr && record.inputs.empty() && record.registrations == 0 &&
                record.senseOperations == 0, "side effects on failure");
    }
}
}  // namespace

int runContractTests() {
    try {
        checkSignatures();
        checkData();
#ifndef CRESCENT_CONTRACTS_ONLY
        checkDefaultFactory();
#endif
        checkAssembly();
        checkRoundTrip();
        checkFailure(Failure::SenseFactory);
        checkFailure(Failure::Injection);
    } catch (const std::exception& error) {
        std::cerr << "contract_tests: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
