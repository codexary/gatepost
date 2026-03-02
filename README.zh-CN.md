[English](README.md) | 简体中文

# Gatepost

Gatepost 是 Elsworne 的场馆入场系统。每台闸机设备是带有逐行输入条码扫描器和闸机继电器的小型 Linux 计算机。`gated` 用本地票单验证门票，断网时也能运行。场馆 hub 将从数据中心同步票单、分发给闸机、收集扫描记录并通知工作人员。`libgate` 保存票单，以后会加入协议和加密代码。`gate-hub` 和网络实验环境会在后续里程碑加入。

此里程碑中，单个 `gated` 进程从标准输入读取以换行结尾的条码，输出 `ACCEPT` 或 `REJECT`，并在该进程内防止重复使用。所有门票都是合成数据，由 `tools/gen_tickets.py` 生成。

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
