#ifndef CRESCENT_COGNITION_EVALUATE_H
#define CRESCENT_COGNITION_EVALUATE_H

#include <crescent/Sense.h>

namespace crescent {

// A negative required fact outweighs uncertainty in the same observation.
inline FactValue evaluate(const Observation& observation, bool requireSuitcase) {
    if (observation.yellow == FactValue::No ||
        (requireSuitcase && observation.pullsSilver == FactValue::No)) {
        return FactValue::No;
    }
    if (observation.yellow != FactValue::Yes ||
        (requireSuitcase && observation.pullsSilver != FactValue::Yes)) {
        return FactValue::Unknown;
    }
    return FactValue::Yes;
}

}  // namespace crescent

#endif  // CRESCENT_COGNITION_EVALUATE_H
