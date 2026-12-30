#include "Session.h"

#include <functional>
#include <future>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {
using namespace crescent;

void require(bool ok, const char* reason) {
    if (!ok) throw std::runtime_error(reason);
}

struct Record {
    std::vector<std::string> sent;
    std::function<void(Message)> deliver;
    int registrations = 0;
    int destroyed = 0;
};

class FakeCognition final : public Cognition {
public:
    explicit FakeCognition(Record& record) : record_(record) {}
    ~FakeCognition() override {
        record_.deliver = {};
        ++record_.destroyed;
    }
    void onMessage(std::function<void(Message)> handler) override {
        ++record_.registrations;
        record_.deliver = std::move(handler);
    }
    void send(std::string text) override {
        require(record_.deliver && record_.registrations == 1, "send before registration");
        record_.sent.push_back(std::move(text));
    }
private:
    Record& record_;
};

void forwardInput() {
    Record record;
    std::istringstream input("\n  留意出口穿黄色外套的人。　\n \t\n?\n/exit\nignored\n");
    std::ostringstream output;
    require(cli::run(std::make_unique<FakeCognition>(record), input, output) == 0, "input failed");
    require(record.registrations == 1 && record.destroyed == 1, "invalid session lifetime");
    require(record.sent == std::vector<std::string>{"  留意出口穿黄色外套的人。　", " \t", "?"},
            "client changed input or forwarded exit");
}

struct Output : std::stringbuf {
    std::vector<std::string> flushed;
    int sync() override {
        flushed.push_back(str());
        return 0;
    }
};

// The read cannot return EOF until the other thread has delivered both messages.
struct IdleInput : std::streambuf {
    std::function<void()> whileReading;
    int_type underflow() override {
        std::async(std::launch::async, whileReading).get();
        return traits_type::eof();
    }
};

void idleDelivery() {
    Record record;
    Output buffer;
    std::ostream output(&buffer);
    IdleInput source;
    std::istream input(&source);
    source.whileReading = [&] {
        require(record.registrations == 1 && record.sent.empty(), "not ready before first read");
        record.deliver({MessageKind::Reply, "相同正文"});
        require(buffer.flushed == std::vector<std::string>{"[回复] 相同正文\n"}, "reply not flushed");
        record.deliver({MessageKind::Reminder, "相同正文"});
        require(buffer.flushed.size() == 2 && buffer.flushed.back() == "[回复] 相同正文\n[提醒] 相同正文\n",
                "reminder not visible during read");
    };
    input.exceptions(std::ios::badbit);
    require(cli::run(std::make_unique<FakeCognition>(record), input, output) == 0, "idle read failed");
    require(record.destroyed == 1 && !record.deliver && buffer.flushed.size() == 2, "idle lifetime");
}

void exitPaths() {
    for (const auto mode : {"exit", "eof", "error"}) {
        Record record;
        const bool bad = std::string(mode) == "error";
        std::istringstream input(std::string(mode) == "exit" ? "/exit\nignored" : "");
        if (bad) input.setstate(std::ios::badbit);
        std::ostringstream output;
        int result = cli::run(std::make_unique<FakeCognition>(record), input, output);
        require((result != 0) == bad, "wrong exit status");
        require(record.sent.empty() && record.registrations == 1 && record.destroyed == 1 && !record.deliver,
                "invalid shutdown");
    }
}
}  // namespace

int runClientTests() {
    try {
        forwardInput();
        idleDelivery();
        exitPaths();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "client: " << error.what() << '\n';
        return 1;
    }
}
