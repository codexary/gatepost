English | [简体中文](lock-order.zh-CN.md)

# Hub lock order

When both locks are needed, acquire `store_lock` before `stats_lock` and release
them in reverse order. `metrics_record` and `metrics_snapshot` follow this rule.
Do not wait for I/O while holding either lock. The earlier `metrics_snapshot`
acquired them in reverse order; a simultaneous scan and snapshot could each
hold one lock while waiting for the other. `tests/test_lock_order.c` in the
commit that took the two locks in the opposite order demonstrates that hang, and `scripts/lock-order-helgrind.sh` reports the
inversion. Admission's per-ticket mutex is never held while acquiring either
of these locks.
A lookup or scan first acquires `store_lock`; a scan may then
acquire a per-ticket admission mutex. No path acquires `store_lock` while
holding a ticket mutex.

The report store holds its own `lock` across journal writes and never holds it
with `store_lock`. After `reports_record` returns for a new report, the hub
marks its ticket under `store_lock`, then the ticket's admission lock, as a
scan does. Startup journal loading marks tickets before any listener starts.
