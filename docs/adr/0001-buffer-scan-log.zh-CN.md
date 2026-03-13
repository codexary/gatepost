[English](0001-buffer-scan-log.md) | 简体中文

# ADR 0001：用长期持有的缓冲流写扫描诊断日志

## 状态（Status）

2026-03-12 已采纳。

## 背景（Context）

Gate 3 崩溃修好后，现场反映扫码到答复有等待。[最初加入扫描日志的提交](https://github.com/codexary/gatepost/tree/e396de127b0ba8d3096a1a284db2cbc40715cdf1) 中的实现每次扫描重新打开日志，分别用五个 `write` 写出前缀、条码、分隔符、决定和换行，然后关闭文件，最后才输出答复。扫描器本身逐字节调用 `poll` 与 `read`；在记录的 aarch64 系统调用中，等待显示为 `ppoll`，票务决定在用户态内存中完成。

实验记录来自 Docker Desktop LinuxKit `7.0.14-linuxkit`、aarch64、debug 构建，1000 张不同合成票逐张发送并等待答复。修复前 p50 为 148.3 µs，p99 为 840.8 µs。往返测量还包括管道通信、调度、读入和查票，不能把所有时间归给日志。

## 决定（Decision）

在读扫描前用 `fopen(path, "a")` 打开诊断日志一次。每条记录用 `fprintf` 格式化到长期持有的 `FILE *` 流，允许用户态缓冲；标准输出仍每次 `fflush(stdout)`，及时返回决定。正常 EOF 或错误退出时检查 `fclose`，把刷新失败报告为错误状态。缓冲日志及错误路径清理均见[这项改动完成时的代码](https://github.com/codexary/gatepost/tree/0aceec01059969810907a7710e2bbed80dc72823)。

## 考虑过的方案（Alternatives considered）

- 每扫重新打开、逐字段写入：日志立即交给内核，但每次扫描都付出打开、五次写入和关闭的成本；短写也需处理。
- 长期持有描述符，拼好整行后每扫调用一次 `write`：减少调用，但答复前仍有一次日志系统调用，还需自行处理短写。
- 每扫刷新 `FILE *`：缩小进程崩溃时丢失用户态缓冲的范围，但每条扫描仍等待日志系统调用。

## 后果（Consequences）

相同记录环境下，缓冲流版本的 p50 为 9.8 µs，p99 为 117.1 µs。单次扫描 trace 显示 `write(1, "ACCEPT\n", 7)` 先送出答复，输入 EOF 后才有 38 字节日志 `write` 和 `close`。这些是该环境中的观察值，不是所有设备的延迟上界。

进程崩溃可能丢失尚在用户态缓冲区中的尾部记录；`write` 成功也不等于物理介质持久化。这份日志只用于诊断，不能作为每次放行必须立即持久化的入场账本。后续离线报告须单独解决耐久性。`tests/test_logging.py` 覆盖正常记录、`/dev/full` 上的关闭时刷新失败，以及 stdout 失败后的清理；`tests/test_device.py` 检查答复及模拟器输出行为。
