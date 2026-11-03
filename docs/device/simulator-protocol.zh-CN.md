[English](simulator-protocol.md) | 简体中文

# 闸机设备模拟器协议

这是 `gated` 与模拟器之间的线缆协议。模拟器是 TCP 服务端；每台闸机由 `gated` 建立**两条独立连接**，分别传送扫描输入和输出命令。每条连接使用 ASCII 行，以 LF (`\n`) 结尾。扫描输入行最多 517 字节，**包括 LF**（`SCAN ` 加 511 字节条码和 LF）；其他行仍最多 256 字节，包括 LF。发送方不得发送更长的行。接收方记录并忽略未知、格式错误或过长的行；过长的行须丢弃到 LF 后才能处理下一行。本协议不用 CRLF、二进制帧或确认消息。命令在收到 LF 后才完整；命令内不能包含 LF、CR、NUL 或非 ASCII 字节。

团队的浏览器模拟器 [`gatepost-sim`](https://github.com/codexary/gatepost-sim) 实现了这个协议中模拟器一侧。

两条连接都由 `gated` 发起。连接丢失或被拒绝后，每秒重试一次。模拟器可按任意顺序接受两条连接，通过 `HELLO` 中的闸机标识关联。模拟器缺席相当于硬件断开：`gated` 记录故障、保留票务状态并继续重试。扫描连接断开时不会收到新扫描。输出连接断开期间的命令可能丢失；重新连接后，模拟器不得补执行旧的继电器命令。每次输出连接重建后，`gated` 在 `HELLO` 后发送当前网络 LED 状态。

## 握手与标识

连接扫描端口后，`gated` 立即发送：

```text
HELLO <gate-id> scanner 1\n
```

连接输出端口后发送：

```text
HELLO <gate-id> outputs 1\n
```

协议版本字面值为 `1`。`<gate-id>` 是非空 ASCII 字符串，不含空白，最多 63 字节。模拟器在执行任何命令前应验证对应的 `HELLO`。同一闸机的两个端口及重连使用固定的闸机标识。主机和端口在启动时由 `--scanner sim:HOST:PORT`、`--outputs sim:HOST:PORT` 选择，线上不协商。每个端口可以服务多台闸机。

## 扫描连接

`HELLO` 之后，模拟器每次扫描发送一行：

```text
SCAN <barcode>\n
```

`<barcode>` 是非空 ASCII 字符串，最多 `GATE_BARCODE_MAX`（511）字节，不含空白。一次物理扫描只发送一次。无效或过长条码由闸机作为一次扫描拒绝，不得分成多次扫描。模拟器不发送其他扫描命令。`gated` 记录并忽略未知命令行。

## 输出连接

`HELLO` 后，`gated` 可发送：

```text
LIGHT GREEN\n
LIGHT RED\n
LIGHT OFF\n
RELAY OPEN <milliseconds>\n
LED NET ON\n
LED NET OFF\n
```

`<milliseconds>` 是以毫秒为单位的无符号十进制保持时间，默认 2000，可配置为其他正值。`RELAY OPEN` 解锁转闸这么久；模拟器负责计时并重新上锁。`LIGHT GREEN` 和 `LIGHT RED` 替换当前灯光状态；`LIGHT OFF` 关闭两灯。`LED NET ON` 表示闸机认为场馆 hub 可达，`OFF` 表示不可达。在实现 hub 通信以前，LED 一直关闭。它不表示模拟器连接状态。

ACCEPT 时，`gated` 依次发送 `LIGHT GREEN`、`RELAY OPEN <hold>`，保持时间结束后发送 `LIGHT OFF`。REJECT 时发送 `LIGHT RED`，一秒后发送 `LIGHT OFF`。模拟器按到达顺序执行命令。新决定可以覆盖旧灯光状态。继电器没有 `CLOSE` 命令，到期自动关闭。有人推动转闸时，模拟器可发送 `PASSED\n`。`gated` 记录此事件，它不是新的票务决定。双方记录并忽略未知行。

`stdout` 输出后端仍用于命令行测试，每次扫描恰好输出一行 `ACCEPT` 或 `REJECT`。这两个词不是模拟器线缆命令。

## 示例

```text
扫描端：gated -> 模拟器  HELLO gate-3 scanner 1\n
扫描端：模拟器 -> gated  SCAN GP-000000000000\n
输出端：gated -> 模拟器  HELLO gate-3 outputs 1\n
输出端：gated -> 模拟器  LED NET OFF\n
输出端：gated -> 模拟器  LIGHT GREEN\n
输出端：gated -> 模拟器  RELAY OPEN 2000\n
输出端：模拟器 -> gated  PASSED\n
输出端：gated -> 模拟器  LIGHT OFF\n
```

每条箭头表示对应 TCP 连接上的一个方向。TCP 可能拆分或合并写入；应按 LF 而不是按 `recv` 次数解析。模拟器测试应确认闸机标识相同的两台闸机不会意外共享扫描流，重连也不会重放扫描。
