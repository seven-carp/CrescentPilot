#ifndef CRESCENT_CLI_SESSION_H
#define CRESCENT_CLI_SESSION_H

#include <crescent/Cognition.h>

#include <istream>
#include <memory>
#include <ostream>
#include <stdexcept>
#include <string>

namespace crescent::cli {

inline int run(std::unique_ptr<Cognition> agent, std::istream& input, std::ostream& output) {
    if (!agent) throw std::runtime_error("Cognition initialization failed");
    agent->onMessage([&output](Message message) {
        output << (message.kind == MessageKind::Reminder ? "[提醒] " : "[回复] ")
               << message.text << '\n' << std::flush;
    });

    std::string line;
    while (std::getline(input, line) && line != "/exit") {
        if (!line.empty()) agent->send(line);
    }
    // Wait for any in-flight delivery before inspecting the output stream.
    agent.reset();
    return input.bad() || (input.fail() && !input.eof()) || !output ? 1 : 0;
}

}  // namespace crescent::cli

#endif  // CRESCENT_CLI_SESSION_H
