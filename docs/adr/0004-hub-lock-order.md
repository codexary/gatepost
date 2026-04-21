English | [简体中文](0004-hub-lock-order.zh-CN.md)

# ADR 0004: One order for the hub's store and statistics locks

Status: Accepted

Decision date: 2026-04-16

## Context

At the 2026-04-11 sixteen-gate event, staff reported one ticket admitted at two online gates. The hub's unsynchronised check and update allowed two workers to accept it. Per-ticket admission now uses one mutex; the CAS path is retained for comparison tests. A separate defect in the statistics path made `metrics_record` acquire `store_lock` then `stats_lock`, while `metrics_snapshot` acquired them in reverse. The barrier test reproduces the wait cycle, and Helgrind reports the reversed order.

## Decision

Any path needing both statistics locks acquires `store_lock` before `stats_lock` and releases them in reverse order. Neither path waits for I/O while holding these locks. The hub does not acquire either statistics lock while holding a per-ticket admission mutex.

The implementation and `docs/concurrency/lock-order.md` use this rule. Admission decides the reply before `metrics_record`: a metrics failure is logged and counted, but does not change `ACCEPT` or `REJECT` into `ERROR`. An admission lock failure before a decision still returns `ERROR`; an unlock failure after a decision is logged without discarding that decision.

## Consequences

The reversed two-lock cycle is removed. At this code state, the debug CTest run passed 10/10 tests, including `lock_order` and `metrics_failure`; the Helgrind order check reported zero errors. New paths taking both locks still require review against this order.

## Trade-off

Keeping two locks preserves separate protected regions, but every new path that takes both must follow the order. A single lock would remove this particular ordering rule and combine those regions.
