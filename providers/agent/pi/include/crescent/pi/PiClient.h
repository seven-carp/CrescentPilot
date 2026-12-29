#ifndef CRESCENT_PI_CLIENT_H
#define CRESCENT_PI_CLIENT_H

#include <cstdint>
#include <memory>
#include <string>

namespace crescent::pi {

class PiProcess;

// One local Pi session. Submit turns sequentially; discard the client on RPC failure.
class PiClient {
public:
    explicit PiClient(const std::string& systemPrompt);
    ~PiClient();

    std::string prompt(const std::string& message);

private:
    std::unique_ptr<PiProcess> process_;
    std::uint64_t sequence_ = 0;
};

}  // namespace crescent::pi

#endif  // CRESCENT_PI_CLIENT_H
