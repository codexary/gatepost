[English](README.md) | 简体中文

# Gatepost

Gatepost 是 Elsworne 的场馆入场系统。每台闸机设备是带有逐行输入条码扫描器和闸机继电器的小型 Linux 计算机。`gated` 用本地票单验证门票，断网时也能运行。场馆 hub 从数据中心同步票单、分发给闸机、收集扫描记录并通知工作人员。`libgate` 保存票单。

`gated` 读取以换行结尾的条码，根据本地票单做决定，并驱动转闸输出。默认从标准输入读取并输出 `ACCEPT` 或 `REJECT`。串口扫描器使用 `--scanner tty:/dev/ttyACM0`，实体设备的 GPIO 使用 `--outputs gpio:/dev/gpiochip0`。偏移量由 `GATEPOST_GPIO_GREEN`、`GATEPOST_GPIO_RED`、`GATEPOST_GPIO_RELAY`、`GATEPOST_GPIO_NET` 设置（默认 0–3）。GPIO 后端只在 CI 中编译和做类型检查；设备行为用模拟器验证，没有在实体闸机上运行过。`--scanner sim:HOST:PORT` 和 `--outputs sim:HOST:PORT` 遵循[模拟器协议](docs/device/simulator-protocol.zh-CN.md)。`--gate-id` 标识设备。环境变量 `GATEPOST_SCANNER`、`GATEPOST_OUTPUTS`、`GATEPOST_GATE_ID` 是相应的回退设置。所有门票都是合成数据，由 `tools/gen_tickets.py` 生成。

## 构建和测试

安装 Docker，在仓库根目录运行：

```sh
./scripts/dev.sh build debug
./scripts/dev.sh test debug
./scripts/dev.sh shell
```

在构建容器内运行：

```sh
python3 tools/gen_tickets.py 10 build/tickets.txt
printf 'GP-000000000000\nGP-000000000000\n' | build/debug/gated build/tickets.txt
```

输出依次是 `ACCEPT` 和 `REJECT`。CMake 提供 `debug`、`release`、`asan`、`tsan` presets。镜像包含实验脚本所需的 gdb 和 strace。
