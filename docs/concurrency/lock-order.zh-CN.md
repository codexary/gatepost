[English](lock-order.md) | 简体中文

# Hub lock 顺序

需要同时使用两把 lock 时，先获取 `store_lock`，再获取 `stats_lock`，释放时逆序。
`metrics_record` 和 `metrics_snapshot` 都遵守此规则。持锁时不等待 I/O。早期
`metrics_snapshot` 以相反顺序获取锁；同时执行的 scan 和 snapshot 可能各持有
一把锁并等待另一把。锁顺序相反的那次提交中的 `tests/test_lock_order.c` 复现了这个
hang，`scripts/lock-order-helgrind.sh` 报告顺序反转。获取这两把锁时，不持有
admission 的每张票 mutex。
