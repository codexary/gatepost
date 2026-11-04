# Hub MAC test, 2026-10-15

- Run by: Ben Carter
- Commit: `b474585ebcc7d145cb29dd831a198e41b7570da5` (`test(gate-hub): show that scan and report MACs are interchangeable and cover half the report id`) for the first block; `ac9b11a909a331178bafcac2e93891523ee56641` (`fix(security): bind gate MACs to the message type and the full report id`) for the second block; `73499d2af8143723a047f33699efa48f4c5d4775` (`test(gate-hub): show that the line protocol skips gate MACs`) for the third block; `578bf0d75e34e1dadb50dd426d1dfb39a52920d2` (`fix(security): refuse line-protocol scans once gate keys are configured`) for the fourth block
- Commands, from the repository root: `ctest --preset debug -R "^hub_mac$" --output-on-failure`; in the build container after `./scripts/dev.sh build debug`, once on each commit above, in that order
- Output: First block: the run on the test that swaps scan and report MACs (exit status 8). Second block: the run on its fix. Third block: the run on the test of line-protocol scans (exit status 8). Fourth block: the run on its fix.

The output lines are shown as printed.
输出各行照原样列出。

```text
Test project /src/build/debug
    Start 14: hub_mac
1/1 Test #14: hub_mac ..........................***Failed    0.18 sec
....FF..
======================================================================
FAIL: test_report_mac_covers_id_suffix (__main__.HubMac.test_report_mac_covers_id_suffix)
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_hub_mac.py", line 168, in test_report_mac_covers_id_suffix
    self.refused(9, changed)
  File "/src/tests/test_hub_mac.py", line 104, in refused
    self.assertEqual(self.rpc(kind, payload)[0], 127)
AssertionError: 10 != 127

======================================================================
FAIL: test_scan_mac_cannot_authenticate_report (__main__.HubMac.test_scan_mac_cannot_authenticate_report)
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_hub_mac.py", line 158, in test_scan_mac_cannot_authenticate_report
    self.refused(9, self.report(report_id=report_id, mac=mac))
  File "/src/tests/test_hub_mac.py", line 104, in refused
    self.assertEqual(self.rpc(kind, payload)[0], 127)
AssertionError: 10 != 127

----------------------------------------------------------------------
Ran 8 tests in 0.146s

FAILED (failures=2)


0% tests passed, 1 tests failed out of 1

Total Test time (real) =   0.18 sec

The following tests FAILED:
	 14 - hub_mac (Failed)
Errors while running CTest
```

```text
Test project /src/build/debug
    Start 14: hub_mac
1/1 Test #14: hub_mac ..........................   Passed    0.17 sec

100% tests passed, 0 tests failed out of 1

Total Test time (real) =   0.18 sec
```

```text
Test project /src/build/debug
    Start 14: hub_mac
1/1 Test #14: hub_mac ..........................***Failed    0.19 sec
FFF.........
======================================================================
FAIL: test_configured_line_scans_do_not_consume_ticket (__main__.HubMac.test_configured_line_scans_do_not_consume_ticket) (line='SCAN GP-000000000001\n')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_hub_mac.py", line 222, in test_configured_line_scans_do_not_consume_ticket
    self.assertEqual(replies.readline(), b'ERROR\n')
AssertionError: b'ACCEPT\n' != b'ERROR\n'

======================================================================
FAIL: test_configured_line_scans_do_not_consume_ticket (__main__.HubMac.test_configured_line_scans_do_not_consume_ticket) (line='SCAN gate2 GP-000000000001\n')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_hub_mac.py", line 222, in test_configured_line_scans_do_not_consume_ticket
    self.assertEqual(replies.readline(), b'ERROR\n')
AssertionError: b'REJECT\n' != b'ERROR\n'

======================================================================
FAIL: test_configured_line_scans_do_not_consume_ticket (__main__.HubMac.test_configured_line_scans_do_not_consume_ticket)
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_hub_mac.py", line 226, in test_configured_line_scans_do_not_consume_ticket
    self.assertEqual(self.rpc(3, self.scan('gate2', 1, barcode, mac)), (4, b'ACCEPT'))
AssertionError: Tuples differ: (4, b'REJECT') != (4, b'ACCEPT')

First differing element 1:
b'REJECT'
b'ACCEPT'

- (4, b'REJECT')
+ (4, b'ACCEPT')

----------------------------------------------------------------------
Ran 10 tests in 0.158s

FAILED (failures=3)


0% tests passed, 1 tests failed out of 1

Total Test time (real) =   0.20 sec

The following tests FAILED:
	 14 - hub_mac (Failed)
Errors while running CTest
```

```text
Test project /src/build/debug
    Start 14: hub_mac
1/1 Test #14: hub_mac ..........................   Passed    0.19 sec

100% tests passed, 0 tests failed out of 1

Total Test time (real) =   0.20 sec
```
