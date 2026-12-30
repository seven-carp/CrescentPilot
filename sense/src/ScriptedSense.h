#ifndef CRESCENT_SENSE_SCRIPTED_SENSE_H
#define CRESCENT_SENSE_SCRIPTED_SENSE_H

#include <crescent/Sense.h>

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <thread>

namespace crescent::detail {

// Each instance has a separate wakeup domain. A manual clock uses the same
// mutex as command admission so a time change cannot miss the next wait.
struct Schedule {
    using Clock = std::chrono::steady_clock;
    std::mutex mutex;
    std::condition_variable changed;
    std::optional<Clock::time_point> manualTime;
    bool drained = false;
    bool closed = false;
};

using StartWorker = std::thread (*)(std::function<void()>);
std::unique_ptr<Sense> makeScriptedSense(std::shared_ptr<Schedule> schedule,
                                         StartWorker start = nullptr);

}  // namespace crescent::detail

#endif  // CRESCENT_SENSE_SCRIPTED_SENSE_H
