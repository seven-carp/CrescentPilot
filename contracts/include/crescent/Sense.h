#ifndef CRESCENT_SENSE_H
#define CRESCENT_SENSE_H

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <variant>
#include <vector>

namespace crescent {

// A revision belongs to one plan. Compare both fields when matching events.
struct PlanKey {
    std::uint64_t planId;
    std::uint64_t planRevision;
};

enum class Fact { YellowOuterwear, PullsSilverSuitcase };
// Unknown means the fact was not checked or could not be determined.
enum class FactValue { Unknown, No, Yes };

struct PerceptionPlan {
    PlanKey key;
    std::string sourceId;
    std::vector<Fact> requiredFacts;  // Nonempty set; order and duplicates are irrelevant.
};

struct Observation {
    PlanKey key;  // Snapshot at sampling time, not delivery time.
    std::string candidateRef;
    FactValue yellow;
    FactValue pullsSilver;
};

enum class PlanState { Running, Rejected, Cancelled };

struct PlanStatus {
    PlanKey key;  // Requested key, or last running key on cancellation (revision 0 if none).
    PlanState state;
    std::uint64_t runningRevision;  // Actual revision for this ID, or 0 if not running.
    std::string reason;
};

using SenseEvent = std::variant<PlanStatus, Observation>;

// Reports observations for a plan. The caller decides when to send reminders.
class Sense {
public:
    static std::unique_ptr<Sense> create();
    virtual ~Sense() = default;

    // Register once before commands. Events may arrive before a command returns.
    virtual void onEvent(std::function<void(SenseEvent)> handler) = 0;
    // Submit a complete plan. Only a matching Running status confirms activation.
    virtual void apply(PerceptionPlan plan) = 0;
    // Terminates all revisions of this ID, even when cancellation precedes installation.
    virtual void cancel(std::uint64_t planId) = 0;
};

}  // namespace crescent

#endif  // CRESCENT_SENSE_H
