# CrescentPilot

> “帮我留意一下出口，看到穿黄色外套的人就提醒我。”
>
> “对了，他还拉着一个银色行李箱。”

CrescentPilot 想让车机记住你交代的事。你可以随时补充条件，或说一句「不用了」。

`cognition_cli` 仍通过本机 Pi 提供文字对话，尚未接入持续观察和主动提醒。

认知库 `crescent::cognition` 可通过 `Cognition::create(std::unique_ptr<Sense>)` 接收感知实例。它支持创建、追加条件和停止提醒，等对应版本的运行确认后才根据观察发送模拟提醒。`cognition_tests` 用测试替身注入观察，运行真实认知代码。

感知库 `crescent::sense` 的 `Sense::create()` 创建脚本感知实例。首次安装后第 5、10、11 秒采样；修订不重置计时，未请求的事实为 `Unknown`。`sense_tests` 用内部时钟控制同一份脚本，不连接相机或模型。`crescent::crescent` 的 `Cognition::create()` 装配两个真实引擎；根工程 `contract_tests` 检查真实工厂能创建和释放实例，并通过独立的记录型函数检查所有权。这不代表产品 CLI 已完成端到端验收。

## 构建环境

在 macOS 或 Linux 上准备好 C++17 编译器、CMake 3.18+（含 CTest）和对应的构建工具（如 Make 或 Ninja）。以下命令均从仓库根目录执行，构建文件和编译产物放在 `build/` 下。

- **仅运行测试**：上述工具即可，无需 Pi、模型或 JSON 库，可直接跳到[仅编译和运行测试](#仅编译和运行测试)。
- **编译对话程序**：另需 nlohmann/json 3.11+。macOS 可用 `brew install nlohmann-json`。找不到系统安装时，也会查找 `build/.tools/nlohmann_json/include/nlohmann/json.hpp`。
- **运行对话程序**：确保 `command -v pi` 能找到支持 RPC 的 `pi` 命令（项目使用 1.11.0），并已配置好模型。

## macOS 一键编译和测试

准备好上述编译工具和 nlohmann/json 后，在仓库根目录执行：

```sh
./scripts/build-macos.sh
```

脚本使用 Make 配置根工程，编译认知库、感知库、默认装配库、Pi 提供方、`cognition_cli` 和测试，随后运行全部 CTest 测试。任一步失败都会返回非零退出码。默认构建 Release；调试时用 `./scripts/build-macos.sh Debug`。两种配置分别保存在 `build/macos/Release/` 和 `build/macos/Debug/`，修改源码后重复执行即可增量编译。

构建完成后，可以单独运行测试或启动对话。以下命令只运行已有产物，不会重新编译；修改源码后请先重新执行 `./scripts/build-macos.sh`。

```sh
./scripts/test.sh             # 全部测试
./scripts/test.sh cognition   # 仅认知测试
./scripts/test.sh sense       # 仅感知测试
./scripts/test.sh contracts   # 仅契约测试
./scripts/run.sh              # 启动对话，需要 Pi；输入 /exit 或按 Ctrl+D 退出
```

默认使用 Release。构建过 Debug 后，在命令末尾加 `Debug` 即可，例如 `./scripts/test.sh Debug`、`./scripts/test.sh cognition Debug` 或 `./scripts/run.sh Debug`。

## 编译对话程序、认知库和测试（Release）

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
    -DCRESCENT_BUILD_PI=ON -DCRESCENT_BUILD_SAMPLES=ON -DBUILD_TESTING=ON
cmake --build build
```

`-DBUILD_TESTING=ON` 会生成一个测试程序 `build/tests/crescent_tests`。CTest 中的 `contract_tests`、`cognition_tests` 和 `sense_tests` 使用同一个程序，分别传入 `contracts`、`cognition` 和 `sense`，便于筛选和单独报告结果。手动构建不会自动执行测试。如果只想编译对话程序，配置后执行 `cmake --build build --target cognition_cli`。

运行测试（以下 `ctest` 命令适用于 CMake 3.26+，旧版用法见下文）：

```sh
ctest --test-dir build --output-on-failure --no-tests=error
```

启动对话程序，输入文本开始对话，输入 `/exit` 或按 Ctrl+D 退出：

```sh
./build/samples/cognition_cli/cognition_cli
```

## 仅编译和运行测试

所有测试源码集中在 `tests/`。关闭 Pi，在独立目录构建统一的测试程序，不影响对话程序的构建配置：

```sh
cmake -S . -B build/check-tests -DCMAKE_BUILD_TYPE=Release \
    -DCRESCENT_BUILD_PI=OFF -DBUILD_TESTING=ON
cmake --build build/check-tests --target crescent_tests
ctest --test-dir build/check-tests --output-on-failure --no-tests=error
```

也可直接执行同一个程序，不带参数时在一个进程中运行全部测试：

```sh
./build/check-tests/tests/crescent_tests
./build/check-tests/tests/crescent_tests contracts
./build/check-tests/tests/crescent_tests cognition
./build/check-tests/tests/crescent_tests sense
```

使用 macOS 脚本构建时，将 `build/check-tests` 换为 `build/macos/Release` 或 `build/macos/Debug`。认知、感知各有一例故意让接收器抛错，`Cognition stopped: intentional receiver failure` 和 `Sense stopped: intentional receiver failure` 是预期诊断，以退出码判断结果。

### 独立验证感知与公共契约

从 `sense/` 单独配置只构建感知库和感知组，不需要认知库。只编译库时可将目标换成 `crescent_sense`。

```sh
cmake -S sense -B build/check-sense -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build/check-sense --target crescent_tests
ctest --test-dir build/check-sense --output-on-failure --no-tests=error
```

仅以下独立配置用记录型工厂定义验证无参装配，不链接任一真实引擎。不要用根工程的 Pi OFF 配置代替，也不要复用原来从根目录配置的 `build/check-contracts`。

```sh
cmake -S tests/contracts -B build/check-contracts-only -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build/check-contracts-only --target crescent_tests --verbose
ctest --test-dir build/check-contracts-only --output-on-failure --no-tests=error
```

### 单独开发认知模块

直接从 `cognition/` 配置时，仍使用 `tests/` 的统一入口，但只编入认知测试：

```sh
cmake -S cognition -B build/check-cognition -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build/check-cognition --target crescent_tests
ctest --test-dir build/check-cognition -R '^cognition_tests$' --output-on-failure --no-tests=error
```

只编译库时使用 `cmake --build build/check-cognition --target crescent_cognition`。

修改源码后，重新执行对应的 `cmake --build` 和 `ctest` 命令。CTest 不会重新编译。确认所选测试均为 `Passed`；`--no-tests=error` 让 CTest 在没有找到测试时返回失败。

### CMake 3.18–3.25

旧版 CTest 不支持 `--no-tests=error`。在对应构建目录先检查测试登记，再执行。例如运行三组测试：

```sh
(
  cd build/check-tests &&
  ctest -N | grep -E 'Test +#[0-9]+: contract_tests$' &&
  ctest -N | grep -E 'Test +#[0-9]+: cognition_tests$' &&
  ctest -N | grep -E 'Test +#[0-9]+: sense_tests$' &&
  ctest --output-on-failure
)
```

完整构建时将目录改为 `build`。只运行指定组时，保留该组的登记检查，并在最后一行 `ctest` 后加对应过滤条件，例如 `-R '^sense_tests$'`。单独配置时进入对应构建目录，只检查和运行该组。
