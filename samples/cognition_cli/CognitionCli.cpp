#include "CognitionCli.h"
#include <crescent/pi/PiClient.h>

#include <exception>
#include <iostream>
#include <string>
#include <unistd.h>

namespace crescent::CognitionCli {

int run() {
    try {
        pi::PiClient agent("你是 CrescentPilot 的对话助手。当前仅支持文字对话，"
                           "尚未连接车机，不能执行或声称已开启持续观察、提醒或车辆操作。");
        const bool interactive = isatty(STDIN_FILENO);
        if (interactive) std::cout << "CrescentPilot · 输入 /exit 退出\n";
        std::string input;
        for (;;) {
            if (interactive) std::cout << "> " << std::flush;
            if (!std::getline(std::cin, input) || input == "/exit") break;
            if (input.find_first_not_of(" \t\r") == std::string::npos) continue;
            const auto reply = agent.prompt(input);
            if (!reply.empty()) std::cout << reply << std::endl;
        }
        return std::cin.bad() ? 1 : 0;
    } catch (const std::exception& error) {
        std::cerr << "CrescentPilot: " << error.what() << '\n';
        return 1;
    }
}

}  // namespace crescent::CognitionCli
