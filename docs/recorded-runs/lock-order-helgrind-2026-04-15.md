# Lock order Helgrind check, 2026-04-15

- Run by: Ben Carter
- Commit: `53dd1070fd27789b54a9e6a4b42179be35bfc901` (`test(gate-hub): reproduce deadlock and Helgrind inversion`) for the defect run; `662550d50b89bb959e29ca57fefa6700f7243a7b` (`fix(gate-hub): enforce store before statistics lock`) for the fixed run
- Commands, from the repository root: `sh scripts/lock-order-helgrind.sh`; in the build container, first with the inverted statistics path, then with the fixed lock order
- Output: Helgrind output of the defect run, then the tail of the fixed run.

The output lines are shown as printed.
输出各行照原样列出。

```text
==133602== Helgrind, a thread error detector
==133602== Copyright (C) 2007-2017, and GNU GPL'd, by OpenWorks LLP et al.
==133602== Using Valgrind-3.19.0 and LibVEX; rerun with -h for copyright info
==133602== Command: build/debug/test_lock_order --order
==133602== ---Thread-Announcement------------------------------------------
==133602== Thread #1 is the program's root thread
==133602== ----------------------------------------------------------------
==133602== Thread #1: lock order "0x1FFF000A98 before 0x1FFF000AC8" violated
==133602== Observed (incorrect) order is: acquisition of lock at 0x1FFF000AC8
==133602==    by 0x108D4B: metrics_snapshot (metrics.c:23)
==133602==    by 0x108B5B: main (test_lock_order.c:29)
==133602==  followed by a later acquisition of lock at 0x1FFF000A98
==133602==    by 0x108D67: metrics_snapshot (metrics.c:26)
==133602==    by 0x108B5B: main (test_lock_order.c:29)
==133602== Required order was established by acquisition of lock at 0x1FFF000A98
==133602==    by 0x108CD3: metrics_record (metrics.c:13)
==133602==    by 0x108B3F: main (test_lock_order.c:28)
==133602==  followed by a later acquisition of lock at 0x1FFF000AC8
==133602==    by 0x108CF3: metrics_record (metrics.c:16)
==133602==    by 0x108B3F: main (test_lock_order.c:28)
==133602==  Lock at 0x1FFF000A98 was first observed
==133602==    by 0x108C7F: metrics_init (metrics.c:6)
==133602==    by 0x108AF3: main (test_lock_order.c:24)
==133602==  Address 0x1fff000a98 is on thread #1's stack
==133602==  in frame #2, created by main (test_lock_order.c:22)
==133602==  Lock at 0x1FFF000AC8 was first observed
==133602==    by 0x108C9F: metrics_init (metrics.c:8)
==133602==    by 0x108AF3: main (test_lock_order.c:24)
==133602==  Address 0x1fff000ac8 is on thread #1's stack
==133602==  in frame #2, created by main (test_lock_order.c:22)
scans=1 tickets=0
==133602== Use --history-level=approx or =none to gain increased speed, at
==133602== the cost of reduced accuracy of conflicting-access information
==133602== For lists of detected and suppressed errors, rerun with: -s
==133602== ERROR SUMMARY: 1 errors from 1 contexts (suppressed: 0 from 0)
==133605== the cost of reduced accuracy of conflicting-access information
==133605== For lists of detected and suppressed errors, rerun with: -s
==133605== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
```
