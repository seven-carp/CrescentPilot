#include "PiProcess.h"

#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <poll.h>
#include <spawn.h>
#include <stdexcept>
#include <system_error>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

extern char** environ;

namespace crescent::pi {
namespace {

void check(int error, const char* operation) {
    if (error) throw std::system_error(error, std::generic_category(), operation);
}

void waitFor(int fd, short events, PiProcess::Deadline deadline) {
    pollfd pfd{fd, events, 0};
    for (;;) {
        auto remaining = std::chrono::ceil<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now());
        if (remaining.count() <= 0) throw std::runtime_error("Pi RPC timed out");
        int result = poll(&pfd, 1, static_cast<int>(remaining.count()));
        if (result > 0) return;  // The next send/recv also reports hangup and errors.
        if (result < 0 && errno != EINTR) check(errno, "poll Pi");
    }
}

pid_t launch(int child, const std::string& systemPrompt) {
    std::vector<std::string> args = {
        "pi", "--mode", "rpc", "--no-session", "--no-tools", "--no-extensions",
        "--no-mcp", "--no-skills", "--no-prompt-templates", "--no-context-files",
        "--no-approve", "--system-prompt", systemPrompt
    };
    std::vector<char*> argv;
    for (auto& arg : args) argv.push_back(arg.data());
    argv.push_back(nullptr);

    posix_spawn_file_actions_t actions;
    check(posix_spawn_file_actions_init(&actions), "prepare Pi");
    pid_t pid = -1;
    int error = posix_spawn_file_actions_adddup2(&actions, child, STDIN_FILENO);
    if (!error) error = posix_spawn_file_actions_adddup2(&actions, child, STDOUT_FILENO);
    if (!error) error = posix_spawnp(&pid, "pi", &actions, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    check(error, "start pi (check PATH)");
    return pid;
}

}  // namespace

PiProcess::PiProcess(const std::string& systemPrompt) {
    // One full-duplex channel for RPC. Pi's stderr stays on the terminal.
    int pair[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, pair) == -1) check(errno, "socketpair");
    try {
        for (int fd : pair) {
            if (fcntl(fd, F_SETFD, FD_CLOEXEC) == -1) check(errno, "close-on-exec");
        }
#ifdef SO_NOSIGPIPE
        int enabled = 1;
        if (setsockopt(pair[0], SOL_SOCKET, SO_NOSIGPIPE, &enabled, sizeof(enabled)) == -1)
            check(errno, "disable SIGPIPE");
#endif
        pid_ = launch(pair[1], systemPrompt);
    } catch (...) {
        close(pair[0]);
        close(pair[1]);
        throw;
    }
    close(pair[1]);
    socket_ = pair[0];
}

PiProcess::~PiProcess() {
    // EOF requests shutdown. Keep stdout open for Pi's final events until it exits.
    shutdown(socket_, SHUT_WR);
    char discarded[8192];
    for (int attempt = 0; attempt < 60; ++attempt) {
        const auto result = waitpid(pid_, nullptr, WNOHANG);
        if (result == pid_ || (result < 0 && errno != EINTR)) {
            close(socket_);
            return;
        }
        if (attempt == 40) kill(pid_, SIGTERM);
        recv(socket_, discarded, sizeof(discarded), MSG_DONTWAIT);
        poll(nullptr, 0, 25);
    }
    kill(pid_, SIGKILL);
    while (waitpid(pid_, nullptr, 0) < 0 && errno == EINTR) {}
    close(socket_);
}

void PiProcess::writeLine(std::string line, Deadline deadline) {
    line += '\n';
    int flags = MSG_DONTWAIT;
#ifdef MSG_NOSIGNAL
    flags |= MSG_NOSIGNAL;
#endif
    for (std::size_t offset = 0; offset < line.size();) {
        waitFor(socket_, POLLOUT, deadline);
        auto n = send(socket_, line.data() + offset, line.size() - offset, flags);
        if (n < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)) continue;
        if (n <= 0) check(n == 0 ? EPIPE : errno, "write Pi");
        offset += static_cast<std::size_t>(n);
    }
}

std::string PiProcess::readLine(Deadline deadline) {
    std::size_t scanned = 0;
    for (;;) {
        const auto end = pending_.find('\n', scanned);
        if (end != std::string::npos) {
            auto line = pending_.substr(0, end);
            pending_.erase(0, end + 1);
            return line;
        }
        scanned = pending_.size();
        if (scanned > 16 * 1024 * 1024) throw std::runtime_error("Pi RPC record too large");
        waitFor(socket_, POLLIN, deadline);
        char buffer[8192];
        auto n = recv(socket_, buffer, sizeof(buffer), MSG_DONTWAIT);
        if (n < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)) continue;
        if (n < 0) check(errno, "read Pi");
        if (n == 0) throw std::runtime_error("Pi closed the RPC channel unexpectedly");
        pending_.append(buffer, static_cast<std::size_t>(n));
    }
}

}  // namespace crescent::pi
