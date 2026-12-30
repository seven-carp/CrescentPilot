#ifndef CRESCENT_DEFAULT_ASSEMBLY_H
#define CRESCENT_DEFAULT_ASSEMBLY_H

#include <crescent/Cognition.h>
#include <crescent/Sense.h>

namespace crescent::detail {

using SenseFactory = std::unique_ptr<Sense> (*)();
using CognitionFactory = std::unique_ptr<Cognition> (*)(std::unique_ptr<Sense>);
std::unique_ptr<Cognition> assemble(SenseFactory createSense, CognitionFactory createCognition);

}  // namespace crescent::detail

#endif  // CRESCENT_DEFAULT_ASSEMBLY_H
