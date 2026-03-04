[English](2026-03-03-gate3-null-ticket.md) | 简体中文

# Gate 3 空票指针崩溃——事后复盘草稿

状态：草稿。事故发生在 2026-02-28（周六）晚间活动的入场期间；复盘会议于 2026-03-03 举行，文件名中的日期是会议日期。持续时间和受影响扫描数量还要核对场馆记录。

## 摘要（Summary）

驻场工程师 Fatima Zahra 报告，活动期间 Gate 3 的 `gated` daemon 崩溃，并留下 core file。旧版程序收到不在票单中的条码时，`gate_store_find` 返回 `NULL`；`gate_store_use` 在检查指针之前读取 `ticket->used`。Linux 复现的退出状态为 139；gdb 在 `libgate/tickets.c:50` 的 `gate_store_use` 中看到 `ticket = 0x0`。

## 影响（Impact）

受影响进程停止处理后续扫描，需要重新启动。在模拟器重现 Gate 3 崩溃的场景中，Gate 3 的扫描与输出均离线，其他闸机仍在放行；这说明各闸机进程隔离，不说明现场实际排队人数。现有证据不能给出事故持续时间、排队人数或受影响扫描的确切数量。实验中的条码与票单是合成数据，不是场馆客户数据。

## 时间线（Timeline）

- 2026-02-28（周六）晚间活动入场期间：Fatima 报告 Gate 3 的进程崩溃并留下 core file。停机的准确起止时间待核对场馆记录。
- `a058409` 加入票单与扫描进程，其中包含空指针缺陷；最初的测试只覆盖已知票首次使用和重复使用。
- `682a11c` 加入一条合成未知条码的崩溃复现。
- `b6f9178` 加入未知条码必须拒绝的回归断言。
- `dbec320` 使 `gate_store_use` 在读取 `ticket->used` 前检查 `!ticket`。
- `ff5adc4` 在检查长度后改用有边界依据的 `memcpy` 复制条码；这是另一个加固改动。
- `0736124` 保存 Linux core 的 gdb 检查记录；`b7272e4` 加入 `stdin|tty|sim` 扫描与 `stdout|gpio|sim` 输出接口和模拟器协议。

## 根因与触发条件（Root cause and trigger）

触发条件是扫描条码不在已加载票单中。`gate_store_find` 正确返回 `NULL`，调用者却把它当成有效的 `gate_ticket *`。缺陷是 `gate_store_use` 中对空指针的字段访问。原有测试覆盖了已知票的首次使用和重复使用，没有覆盖未知票。

## 解决过程（Resolution）

`gate_store_use` 现在遇到 `NULL` 返回 `false`，只在找到票时读取 `used`。回归测试断言 `GP-GATE3-UNKNOWN` 被拒绝。修复后记录的一次运行中，已知票首次得到 `ACCEPT`，重复得到 `REJECT`，未知条码也得到 `REJECT`。当前 `gated` 通过 `gated/device.c` 接入扫描和输出设备；`tests/test_device.py` 检查默认标准输入输出、伪终端、模拟器双连接与输出命令；还确认标准输入和伪终端接受 CRLF，而模拟器扫描行中的 CR、NUL 和非 ASCII 字节逐条被拒绝。GPIO 后端仍需在硬件上验证。

## 做得好的地方（What went well）

core 与匹配的调试构建显示了出错帧和局部指针。复现脚本把现场报告缩成一条合成输入。回归断言守住了原测试缺少的路径。

## 做得不好的地方（What went wrong）

调用者没有处理查找函数的 `NULL` 返回值。最初的测试只检查票单中存在的条码。

## 幸运之处（Where we got lucky）

可以用合成数据重现故障，不需要客户票单。关于活动现场后果的进一步判断仍要依赖场馆记录。

## 后续行动（Action items）

- Mateo Rossi：在 `gate_store_use` 检查空指针。已在 `dbec320` 完成。
- Noah Williams：保留未知条码回归断言；补充扫描输入边界和设备协议测试。分别已在 `b6f9178` 和 `b7272e4` 完成。模拟器扫描行校验已在 `d81c94e` 和 `c491417` 中加入测试与修复。票单文件更多校验场景仍待规划。
- Fatima Zahra 与 Grace Kim：核对场馆记录中的事故时间线和受影响扫描，再填写影响数字。待完成。
