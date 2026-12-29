# CrescentPilot

> “帮我留意一下出口，看到穿黄色外套的人就提醒我。”
>
> “对了，他还拉着一个银色行李箱。”

CrescentPilot 想让车机记住你交代的事。你可以随时补充条件，或说一句「不用了」。

当前可运行的是 `cognition_cli`，通过本机 Pi 提供文字对话。持续观察和主动提醒尚未接入。`contract_tests` 独立检查公共接口和默认装配，不依赖真实引擎。

## 构建环境

在 macOS 或 Linux 上准备好 C++17 编译器、CMake 3.18+（含 CTest）和对应的构建工具（如 Make 或 Ninja）。以下命令均从仓库根目录执行，构建文件和编译产物放在 `build/` 下。

- **仅运行测试**：上述工具即可，无需 Pi、模型或 JSON 库，可直接跳到[仅编译和运行契约测试](#仅编译和运行契约测试)。
- **编译对话程序**：另需 nlohmann/json 3.11+。macOS 可用 `brew install nlohmann-json`。找不到系统安装时，也会查找 `build/.tools/nlohmann_json/include/nlohmann/json.hpp`。
- **运行对话程序**：确保 `command -v pi` 能找到支持 RPC 的 `pi` 命令（项目使用 1.11.0），并已配置好模型。

## 编译对话程序和契约测试（Release）

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
    -DCRESCENT_BUILD_PI=ON -DCRESCENT_BUILD_SAMPLES=ON -DBUILD_TESTING=ON
cmake --build build
```

`-DBUILD_TESTING=ON` 让 CMake 生成 `contract_tests` 构建目标并将它注册到 CTest。`cmake --build build` 编译对话程序和测试程序，不自动运行测试。如果只想构建对话程序，把配置命令中的 `-DBUILD_TESTING=ON` 改为 `-DBUILD_TESTING=OFF`，再重新配置和编译。

运行测试（以下 `ctest` 命令适用于 CMake 3.26+，旧版用法见下文）：

```sh
ctest --test-dir build --output-on-failure --no-tests=error
```

启动对话程序，输入文本开始对话，输入 `/exit` 或按 Ctrl+D 退出：

```sh
./build/samples/cognition_cli/cognition_cli
```

## 仅编译和运行契约测试

关闭 Pi，用独立的构建目录 `build/check-contracts/`，避免改变上面对话程序的配置：

```sh
cmake -S . -B build/check-contracts -DCRESCENT_BUILD_PI=OFF -DBUILD_TESTING=ON
cmake --build build/check-contracts --target contract_tests
ctest --test-dir build/check-contracts --output-on-failure --no-tests=error
```

修改源码后，重新执行对应的 `cmake --build` 和 `ctest` 命令。CTest 只运行已编译的程序，不会重新编译。确认输出中有 `contract_tests` 且结果为 `Passed`。`--no-tests=error` 让 CTest 在没有找到测试时返回失败。

### CMake 3.18–3.25

旧版 CTest 不支持 `--no-tests=error`。用以下命令替换上面的 `ctest` 步骤，先检查是否注册了 `contract_tests`，再执行测试。若使用仅测试配置，将 `build` 换成 `build/check-contracts`。

```sh
(
  cd build &&
  ctest -N | grep -E 'Test +#[0-9]+: contract_tests$' &&
  ctest --output-on-failure
)
```
