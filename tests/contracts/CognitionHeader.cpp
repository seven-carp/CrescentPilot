#include <crescent/Cognition.h>

// Clients can create and destroy Cognition without a complete Sense type.
void compileOrdinaryClient() {
    auto cognition = crescent::Cognition::create();
}
