#include "Session.h"

#include <exception>
#include <iostream>

int main() {
    try {
        std::cin.tie(nullptr);
        std::cout << "CrescentPilot 模拟观察 · 输入 ? 查看指令，/exit 退出\n" << std::flush;
        const int result = crescent::cli::run(crescent::Cognition::create(), std::cin, std::cout);
        if (result != 0) std::cerr << "crescent_cli: 终端读写失败\n";
        return result;
    } catch (const std::exception& error) {
        std::cerr << "crescent_cli: " << error.what() << '\n';
        return 1;
    }
}
