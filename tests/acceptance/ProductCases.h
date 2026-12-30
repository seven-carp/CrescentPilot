#ifndef CRESCENT_TESTS_PRODUCT_CASES_H
#define CRESCENT_TESTS_PRODUCT_CASES_H

#include <crescent/Cognition.h>

#include <chrono>
#include <functional>
#include <memory>

namespace acceptance {
using Product = std::unique_ptr<crescent::Cognition>;
using AdvanceTo = std::function<void(std::chrono::seconds)>;

void commands(Product product);
void yellowOnly(Product product, AdvanceTo advance);
void withSuitcase(Product product, AdvanceTo advance);
void stopAndReopen(Product product, AdvanceTo advance);
}  // namespace acceptance

#endif  // CRESCENT_TESTS_PRODUCT_CASES_H
