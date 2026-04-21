[English](0004-hub-lock-order.md) | 简体中文

# ADR 0004：统一 hub 的票单锁与统计锁顺序

状态：已接受

决策日期：2026-04-16

## 背景

2026 年 4 月 11 日的十六闸机活动中，工作人员报告同一张票在两台在线闸机都被放行。hub 原来的检查与占用没有同步，两条 worker 都可能接受。现在每张票用一把 mutex 决定入场；CAS 路径保留用于对照测试。统计路径还出现另一个缺陷：`metrics_record` 先取 `store_lock` 再取 `stats_lock`，`metrics_snapshot` 却反过来。barrier 测试复现相互等待，Helgrind 报告取锁顺序反转。

## 决定

同时需要两把统计锁时，先获取 `store_lock`，再获取 `stats_lock`，释放时顺序相反。持锁期间不等待 I/O；持有单张票的入场 mutex 时，不获取这两把统计锁。

实现和 `docs/concurrency/lock-order.zh-CN.md` 都遵守这条规则。hub 在调用 `metrics_record` 前已经决定扫码回复：统计失败会留下日志并累计次数，但不会把 `ACCEPT` 或 `REJECT` 改成 `ERROR`。取得入场锁失败、尚未作出决定时仍返回 `ERROR`；决定之后解锁失败则记录错误，保留原决定。

## 后果

原来的两锁等待环被消除。在这次修复后的代码上，debug CTest 的 10 项测试全部通过，其中包括 `lock_order` 和 `metrics_failure`；Helgrind 的顺序检查报告零项错误。以后新增同时获取两把锁的路径，仍需按此顺序审查。

## 取舍

保留两把锁让受保护的区域各自独立，但每条同时取两把锁的路径都必须遵守顺序。合并成一把锁可以消除这组顺序要求，也会把两个区域合在一起。
