#ifndef CRESCENT_MESSAGE_H
#define CRESCENT_MESSAGE_H

#include <string>

namespace crescent {

// Reply answers user input; Reminder can arrive without further input.
enum class MessageKind { Reply, Reminder };

struct Message {
    MessageKind kind;
    std::string text;
};

}  // namespace crescent

#endif  // CRESCENT_MESSAGE_H
