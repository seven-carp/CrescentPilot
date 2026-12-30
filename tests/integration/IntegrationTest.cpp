#include "ProductCases.h"
#include "ScriptedSense.h"

#include <chrono>
#include <iostream>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <utility>

namespace {
using namespace std::chrono_literals;
using crescent::detail::Schedule;

void controlled(void (*scenario)(acceptance::Product, acceptance::AdvanceTo)) {
    auto schedule = std::make_shared<Schedule>();
    schedule->manualTime = Schedule::Clock::time_point{};
    auto sense = crescent::detail::makeScriptedSense(schedule);
    auto product = crescent::Cognition::create(std::move(sense));
    scenario(std::move(product), [schedule](std::chrono::seconds offset) {
        std::unique_lock<std::mutex> lock(schedule->mutex);
        const auto target = Schedule::Clock::time_point{} + offset;
        if (target < *schedule->manualTime) throw std::logic_error("clock moved backwards");
        schedule->manualTime = target;
        schedule->drained = false;
        schedule->changed.notify_all();
        // Publication is complete, but the consumer may still be processing observations.
        if (!schedule->changed.wait_for(lock, 3s, [&] { return schedule->drained || schedule->closed; }) ||
            schedule->closed) throw std::runtime_error("Sense stopped or failed to drain");
    });
    if (!schedule->closed) throw std::runtime_error("product did not close Sense");
}
}  // namespace

int runIntegrationTests() {
    try {
        acceptance::commands(crescent::Cognition::create());
        std::cout << "default assembly: commands and shutdown PASS\n";
        controlled(acceptance::yellowOnly);
        std::cout << "yellow only: +5/+10/+11 PASS\n";
        controlled(acceptance::withSuitcase);
        std::cout << "updated conditions: +5/+10/+11 PASS\n";
        controlled(acceptance::stopAndReopen);
        std::cout << "stop and reopen PASS\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "integration: " << error.what() << '\n';
        return 1;
    }
}
