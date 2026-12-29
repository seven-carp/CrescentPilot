#ifndef CRESCENT_COGNITION_H
#define CRESCENT_COGNITION_H

#include <crescent/Message.h>

#include <functional>
#include <memory>
#include <string>

namespace crescent {

class Sense;

// Handles user requests and turns matching observations into reminders.
class Cognition {
public:
    static std::unique_ptr<Cognition> create();
    // Transfers exclusive ownership of a non-null, idle, unregistered Sense.
    static std::unique_ptr<Cognition> create(std::unique_ptr<Sense> sense);
    virtual ~Cognition() = default;

    // Register once before sending. Callbacks run serially; destroy Cognition outside them.
    virtual void onMessage(std::function<void(Message)> handler) = 0;
    // Returns after enqueueing, not after the command takes effect.
    virtual void send(std::string text) = 0;
};

}  // namespace crescent

#endif  // CRESCENT_COGNITION_H
