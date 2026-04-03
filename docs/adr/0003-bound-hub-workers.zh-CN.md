[English](0003-bound-hub-workers.md) | 简体中文

# ADR 0003：限制 hub worker 数量，在线检票交给 hub

## 状态（Status）

已采纳，2026 年 3 月 30 日。

## 背景（Context）

一台场馆 hub 要回答多台闸机。某条连接可能长时间没有输入，同时其他闸机还在等决定。每接收一条连接就创建一条 thread，会使 thread 数量随客户端增长。各闸机又各自保存本地票单：本机的 `used` 标记无法在联网时协调两道门。

## 决策（Decision）

保留 `per-connection` 模式供比较。`pool` 模式中，accept thread 把 socket 描述符放入容量为 64 的环形队列。八条 detached pthread worker 领取描述符，各自服务一条连接直到它关闭。mutex 保护队列下标和数量；`not_empty`、`not_full` 条件变量唤醒等待者，每次等待后都在 `while` 中重新检查条件。

对于本地票单中存在、格式正确的条码，`gated --hub HOST:PORT` 用单独进程在启动时及此后每秒解析 hub 名称，每次尝试限时 300 ms，并保留最近一次成功解析的地址；扫码路径在连接、发送和接收共用的 300 ms 期限内发送 `SCAN gate-id barcode`。hub 的每次 `SCAN` 调用 `gate_store_use`，回复 `ACCEPT` 或 `REJECT`；闸机以该回复为准，并点亮网络 LED。请求失败或回复无效时，闸机关闭网络 LED，用自己的 `used` 状态决定。格式错误或本地未知的条码无需询问 hub，直接拒绝。hub 每次决定及连接打开、关闭都各记一行 `key=value` 日志；闸机仅在 hub 连接状态改变时记 `event=hub_link`，标明在线或离线原因。`scripts/quick-start.py` 启动一台 hub 和两台闸机，展示这些决定及日志。

## 考虑过的方案（Alternatives considered）

- 每连接一条 detached thread：控制流直接，但应用没有给 thread 数设上界。
- 事件循环：可避免空闲 socket 占住 worker，但需要明确维护每条连接的状态，超出这次改动。
- 只在本地决定：每台闸机能独立工作，但在线时也看不到其他闸机的已用状态。
- hub 不可达时拒绝所有扫描：保持单一的在线权威，却会在 hub 或网络故障时停止入场。

## 后果（Consequences）

pool 固定八条服务线程，队列最多保存 64 个已接收的 socket。队列满时，accept thread 等待 worker 取走描述符；内核的 listen backlog 中仍可能有连接。八个空闲客户端可以占满 worker，使排队请求超过闸机期限，触发本地回退。

hub 只在能够回答时担任跨闸机权威。断线期间，两台闸机可能各自放行同一张未用票一次。目前的本地回退只保存在内存里，重连后没有对账。hub 的共享票单由多条 worker 修改，却尚无票单级同步规则；并发 `SCAN` 可能竞争，需要另行修复。当前 LF 结尾的行交换只在 loopback 上使用，不是后续的场馆协议或部署拓扑。
