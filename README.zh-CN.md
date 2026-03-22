[English](README.md) | 简体中文

# Gatepost

## Gatepost 是什么

Gatepost 是 Elsworne 的场馆入场系统。闸机上的 Linux 设备运行 `gated`，读取条码，控制指示灯和转闸。场馆断网时，它仍能根据本地票单放行。场馆的 `hub` 将负责协调各台闸机并分发票单；`libgate` 管理本地票单。

## 快速开始

安装 Docker。在仓库根目录编译调试版本，然后进入构建容器：

```sh
./scripts/dev.sh build debug
./scripts/dev.sh shell
```

在容器内生成测试票单，连续扫描同一张票：

```sh
python3 tools/gen_tickets.py 10 build/tickets.txt
printf 'GP-000000000000\nGP-000000000000\n' | build/debug/gated build/tickets.txt
```

两次结果依次为 `ACCEPT`、`REJECT`。输入 `exit` 离开容器。要观察闸机指示灯和转闸的动作，可使用团队的独立仓库 `gatepost-sim`；通信格式见[模拟器协议](docs/device/simulator-protocol.zh-CN.md)。

## 构建与测试

`./scripts/dev.sh test debug` 在固定的 Linux 构建镜像中运行测试。还可以使用 `release`、`asan` 和 `tsan` 配置。镜像包含排查问题所需的 gdb 和 strace。

## 各部分如何协作

`gated` 会监管读取扫描器的子进程。父进程保留票单及已使用标记，读取进程重启后不会丢失。收到 SIGCHLD、SIGHUP 或 SIGTERM 时，自唤醒管道会唤醒父进程。`READY=1` 只表明读取进程已启动且 `exec` 成功，不能证明硬件已连接。`lab/systemd/gated.service` 提供重启限制、看门狗和系统日志接入。默认情况下，`gated` 从标准输入逐行读取条码，每次扫描向标准输出写一行 `ACCEPT` 或 `REJECT`。实体扫描器可用 `--scanner tty:/dev/ttyACM0`，设备输出可用 `--outputs gpio:/dev/gpiochip0`。GPIO 引脚编号由 `GATEPOST_GPIO_GREEN`、`GATEPOST_GPIO_RED`、`GATEPOST_GPIO_RELAY`、`GATEPOST_GPIO_NET` 指定，默认为 0–3。GPIO 实现只在 CI 中编译和做类型检查；设备行为用模拟器验证，没有在实体闸机上验证过。`--scanner sim:HOST:PORT` 和 `--outputs sim:HOST:PORT` 可连接模拟器。用 `--gate-id ID` 标识闸机；`GATEPOST_SCANNER`、`GATEPOST_OUTPUTS`、`GATEPOST_GATE_ID` 是对应的环境变量。

## 运行与排查

仓库中的门票均为测试数据，可用 `tools/gen_tickets.py` 生成。设备启动时选择扫描器与输出设备。标准输出给出放行结果，标准错误输出给出设备故障。可选的扫描日志文件逐行记录 `barcode=... result=...`，并保持文件打开以减少系统调用。在构建容器内运行 `scripts/scan-syscalls.sh` 和 `scripts/scan-latency.sh`，可查看系统调用与延迟；实测数据见[扫描路径测量](docs/perf/scan-syscalls.zh-CN.md)。

`lab/sigterm_latency.py` 测量各扫描器后端的停止延迟：一组在读取进程空闲时随机发送 SIGTERM，计时到主进程退出；另一组用 gdb 将读取进程停在 `poll` 之前，发送 SIGTERM，从 gdb 脱离前的时间戳计时到读取进程退出。工具需要 gdb；先运行 `./scripts/dev.sh shell` 进入构建容器，再运行 `python3 lab/sigterm_latency.py build/debug/gated 50`。

## 文档

另见[扫描器进程监管](docs/debugging/scanner-supervision.zh-CN.md)。
另见[模拟器协议](docs/device/simulator-protocol.zh-CN.md)、[三号闸机崩溃排查](docs/debugging/gate3-crash.zh-CN.md)和[团队成员](docs/team.zh-CN.md)。
