#include <crescent/Cognition.h>
#include <crescent/Sense.h>

namespace crescent {

// Let Cognition take ownership of Sense and register its event handler.
std::unique_ptr<Cognition> Cognition::create() {
    return Cognition::create(Sense::create());
}

}  // namespace crescent
