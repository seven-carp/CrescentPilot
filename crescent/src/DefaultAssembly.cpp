#include "DefaultAssembly.h"

namespace crescent {

// Let Cognition take ownership of Sense and register its event handler.
std::unique_ptr<Cognition> detail::assemble(CognitionFactory createCognition) {
    return createCognition(Sense::create());
}

std::unique_ptr<Cognition> Cognition::create() {
    return detail::assemble(Cognition::create);
}

}  // namespace crescent
