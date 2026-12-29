#include <crescent/pi/PiClient.h>
#include "PiProcess.h"

#include <chrono>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace crescent::pi {
namespace {
using Json = nlohmann::json;
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

void checkResponse(const Json& record) {
    if (!record.at("success").get<bool>())
        throw std::runtime_error(record.value("error", "Pi rejected the command"));
}

std::string assistantText(const Json& message) {
    if (message.is_null()) throw std::runtime_error("Pi returned no assistant message");
    const auto reason = message.value("stopReason", "");
    if (reason == "error" || reason == "aborted")
        throw std::runtime_error(message.value("errorMessage", "Pi request failed"));

    std::string text;
    for (const auto& block : message.at("content")) {
        if (block.at("type") == "text") text += block.at("text").get<std::string>();
    }
    if (text.empty()) throw std::runtime_error("Pi returned no text");
    return text;
}
}  // namespace

PiClient::PiClient(const std::string& systemPrompt)
    : process_(std::make_unique<PiProcess>(systemPrompt)) {
    const auto deadline = Clock::now() + 20s;
    process_->writeLine(R"({"id":"init","type":"get_state"})", deadline);
    for (;;) {
        const auto event = Json::parse(process_->readLine(deadline));
        if (event.at("type") == "response" && event.value("id", "") == "init") {
            checkResponse(event);
            return;
        }
    }
}

PiClient::~PiClient() = default;

std::string PiClient::prompt(const std::string& message) {
    const auto deadline = Clock::now() + 120s;
    const auto id = std::to_string(++sequence_);
    const Json command = {{"id", id}, {"type", "prompt"}, {"message", message}};
    process_->writeLine(command.dump(), deadline);

    // Session events have no request ID. Do not start another turn until both
    // the matching acknowledgement and the final settlement have arrived.
    bool accepted = false;
    bool settled = false;
    Json reply;
    while (!accepted || !settled) {
        const auto event = Json::parse(process_->readLine(deadline));
        const auto& type = event.at("type");
        if (type == "response" && event.value("id", "") == id) {
            checkResponse(event);
            if (event.contains("data") && event.at("data").value("disposition", "") == "handled")
                return {};
            accepted = true;
        } else if (type == "message_end" && event.at("message").at("role") == "assistant") {
            reply = event.at("message");  // A retry can replace a failed reply.
        } else if (type == "agent_settled") {
            if (event.value("aborted", false)) throw std::runtime_error("Pi request aborted");
            settled = true;
        }
    }
    return assistantText(reply);
}

}  // namespace crescent::pi
