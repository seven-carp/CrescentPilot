#ifndef CRESCENT_PI_PROCESS_H
#define CRESCENT_PI_PROCESS_H

#include <chrono>
#include <string>
#include <sys/types.h>

namespace crescent::pi {

class PiProcess {
public:
    using Deadline = std::chrono::steady_clock::time_point;

    explicit PiProcess(const std::string& systemPrompt);
    ~PiProcess();
    PiProcess(const PiProcess&) = delete;
    PiProcess& operator=(const PiProcess&) = delete;

    void writeLine(std::string line, Deadline deadline);
    std::string readLine(Deadline deadline);

private:
    int socket_ = -1;
    pid_t pid_ = -1;
    std::string pending_;
};

}  // namespace crescent::pi

#endif  // CRESCENT_PI_PROCESS_H
