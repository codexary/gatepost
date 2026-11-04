# UDP scan test, 2026-08-25

- Run by: Noah Williams
- Commit: `e3b9839b2687f3f645be0dd338bf5dfc994bbefd` (`test(udp): expose truncation and future ACK acceptance`)
- Commands, from the repository root: `ctest --preset debug -R "^udp_scan$" --output-on-failure`; in the build container after `cmake --preset debug && cmake --build --preset debug`
- Output: the output of `ctest` (exit status 8).

The output lines are shown as printed.
输出各行照原样列出。

```text
Test project /src/build/debug
    Start 25: udp_scan
1/1 Test #25: udp_scan .........................***Failed    0.48 sec
FAIL datagram_boundaries: AssertionError: oversized datagram was accepted
FAIL gate_sessions: AssertionError: a new source port reset the window of gate1
FAIL acknowledgement_range: AssertionError: client accepted ACK 2 before sending packet 2: window=1 delivered=2 retransmissions=0 elapsed_ms=0 reports_per_sec=2000.00


0% tests passed, 1 tests failed out of 1

Total Test time (real) =   0.48 sec

The following tests FAILED:
	 25 - udp_scan (Failed)
Errors while running CTest
```
