[English](lock-order.md) | 简体中文

# 场馆 hub 的锁顺序

同时需要两把锁时，先获取 `store_lock`，再获取 `stats_lock`，释放时顺序相反。`metrics_record` 和 `metrics_snapshot` 都遵守这一顺序；持锁时不等待 I/O。早期版本的 `metrics_snapshot` 先获取统计锁，扫描操作却先获取票单锁，两个线程各持有一把锁并等待另一把，就会死锁。

`tests/test_lock_order.c` 重现这种等待，`scripts/lock-order-helgrind.sh` 检查锁顺序。获取票单锁或统计锁时，不持有单张票的入场状态 `mutex`。
