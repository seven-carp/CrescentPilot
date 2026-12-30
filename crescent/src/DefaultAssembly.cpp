#include "DefaultAssembly.h"

namespace crescent {

// Let Cognition take ownership of Sense and register its event handler.
std::unique_ptr<Cognition> detail::assemble(SenseFactory createSense, CognitionFactory createCognition) {
    return createCognition(createSense());
}

std::unique_ptr<Cognition> Cognition::create() {
    return detail::assemble(Sense::create, Cognition::create);
}

}  // namespace crescent
