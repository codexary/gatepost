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
scan does. Before a season switch takes `store_lock`, it copies the recorded
barcodes under the report store's lock and releases that lock. Under `store_lock`,
it carries used marks from the old entries by barcode, then marks the copied
barcodes. A report recorded after that copy and before the switch marks its ticket
in the old list, where the switch carries it; but if the ticket is only in the new
list, the old list has no entry to mark. So after the switch, with no lock held,
the hub copies the barcodes a second time, then takes `store_lock` again and marks
them in the new entries, as a report does. A report recorded after the second copy
marks the new entry itself. Startup journal loading marks tickets before any
listener starts.

The snapshot leaf lock protects the current list pointer and reference counts.
`/tickets` and `/metrics` take a reference under this lock, release it, then
write from the immutable snapshot. A season switch takes the leaf lock while
holding `store_lock`; no path takes `store_lock` while holding the leaf lock.
No I/O occurs under the leaf lock.

The 8444 work queue mutex is a leaf. It is held only while adding or taking a connection; no other lock is held and no I/O occurs under it. The full-queue counter is updated after the mutex is released. The 7000 queue keeps its existing behavior: it updates `gatepost_worker_queue_depth` while holding its queue mutex.
