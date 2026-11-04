# Hub MAC test, 2026-10-16

- Run by: Ben Carter
- Commit: `12df4449a4ec1512dcbb1fa682135970b227d428` (`test(gate-hub): expect a reason for every refused scan and report`) for the first block; `a114810eaf73afc485deeeedc0c2b30264409b83` (`feat(gate-hub): log the reason a scan or report is refused`) for the second block
- Commands, from the repository root: `ctest --preset debug -R "^hub_mac$" --output-on-failure`; in the build container after `./scripts/dev.sh build debug`, first on the test commit, then on the fix
- Output: First block: the run on the test commit (exit status 8). Second block: the run on the fix.

The output lines are shown as printed.
输出各行照原样列出。

```text
Test project /src/build/debug
    Start 14: hub_mac
1/1 Test #14: hub_mac ..........................***Failed    0.33 sec
F.FFFF..F.FF.FFF..F.
======================================================================
FAIL: test_configured_line_scans_do_not_consume_ticket (__main__.HubMac.test_configured_line_scans_do_not_consume_ticket)
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_hub_mac.py", line 397, in test_configured_line_scans_do_not_consume_ticket
    self.assertEqual(len(lines), 4)
AssertionError: 1 != 4

======================================================================
FAIL: test_invalid_barcodes_with_keys (__main__.HubMac.test_invalid_barcodes_with_keys)
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_hub_mac.py", line 233, in test_invalid_barcodes_with_keys
    self.check_invalid_barcodes(configured=True)
  File "/src/tests/test_hub_mac.py", line 228, in check_invalid_barcodes
    self.assert_refusals('scan', [('invalid_barcode', gate)] * len(barcodes))
  File "/src/tests/test_hub_mac.py", line 149, in assert_refusals
    self.assertEqual(len(lines), len(expected), 'one diagnostic per refusal')
AssertionError: 0 != 3 : one diagnostic per refusal

======================================================================
FAIL: test_invalid_barcodes_without_keys (__main__.HubMac.test_invalid_barcodes_without_keys)
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_hub_mac.py", line 236, in test_invalid_barcodes_without_keys
    self.check_invalid_barcodes(configured=False)
  File "/src/tests/test_hub_mac.py", line 228, in check_invalid_barcodes
    self.assert_refusals('scan', [('invalid_barcode', gate)] * len(barcodes))
  File "/src/tests/test_hub_mac.py", line 149, in assert_refusals
    self.assertEqual(len(lines), len(expected), 'one diagnostic per refusal')
AssertionError: 0 != 3 : one diagnostic per refusal

======================================================================
FAIL: test_invalid_reports_do_not_persist (__main__.HubMac.test_invalid_reports_do_not_persist)
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_hub_mac.py", line 364, in test_invalid_reports_do_not_persist
    self.assertEqual(len(self.diagnostics('report')), len(payloads))
AssertionError: 0 != 17

======================================================================
FAIL: test_invalid_scans_do_not_consume_ticket (__main__.HubMac.test_invalid_scans_do_not_consume_ticket)
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_hub_mac.py", line 310, in test_invalid_scans_do_not_consume_ticket
    self.assertEqual(len(self.diagnostics('scan')), len(payloads) + 1)
                         ^^^^^^^^^^^^^^^^^^^^^^^^
  File "/src/tests/test_hub_mac.py", line 131, in diagnostics
    self.assertTrue(fields['ticket'] == 'ticket42' or
AssertionError: False is not true : unchecked ticket field

======================================================================
FAIL: test_report_collision_diagnostic (__main__.HubMac.test_report_collision_diagnostic)
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_hub_mac.py", line 219, in test_report_collision_diagnostic
    self.assert_refusals('report', [('report_conflict', GATE)])
  File "/src/tests/test_hub_mac.py", line 149, in assert_refusals
    self.assertEqual(len(lines), len(expected), 'one diagnostic per refusal')
AssertionError: 0 != 1 : one diagnostic per refusal

======================================================================
FAIL: test_report_refusal_diagnostics (__main__.HubMac.test_report_refusal_diagnostics)
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_hub_mac.py", line 203, in test_report_refusal_diagnostics
    self.assert_refusals('report', [(reason, gate) for _, reason, gate in cases])
  File "/src/tests/test_hub_mac.py", line 149, in assert_refusals
    self.assertEqual(len(lines), len(expected), 'one diagnostic per refusal')
AssertionError: 0 != 12 : one diagnostic per refusal

======================================================================
FAIL: test_report_storage_failure_diagnostic (__main__.HubMac.test_report_storage_failure_diagnostic)
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_hub_mac.py", line 248, in test_report_storage_failure_diagnostic
    self.assert_refusals('report', [('storage_failed', GATE)])
  File "/src/tests/test_hub_mac.py", line 149, in assert_refusals
    self.assertEqual(len(lines), len(expected), 'one diagnostic per refusal')
AssertionError: 0 != 1 : one diagnostic per refusal

======================================================================
FAIL: test_scan_refusal_diagnostics (__main__.HubMac.test_scan_refusal_diagnostics)
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_hub_mac.py", line 177, in test_scan_refusal_diagnostics
    self.assert_refusals('scan', [(reason, gate) for _, reason, gate in cases])
  File "/src/tests/test_hub_mac.py", line 149, in assert_refusals
    self.assertEqual(len(lines), len(expected), 'one diagnostic per refusal')
AssertionError: 0 != 12 : one diagnostic per refusal

======================================================================
FAIL: test_scan_ticket_fields (__main__.HubMac.test_scan_ticket_fields) (configured=False)
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_hub_mac.py", line 269, in test_scan_ticket_fields
    lines = self.diagnostics('scan')
            ^^^^^^^^^^^^^^^^^^^^^^^^
  File "/src/tests/test_hub_mac.py", line 120, in diagnostics
    self.assertTrue(secret.encode() not in logs, 'barcode, signature, key or MAC in logs')
AssertionError: False is not true : barcode, signature, key or MAC in logs

======================================================================
FAIL: test_scan_ticket_fields (__main__.HubMac.test_scan_ticket_fields) (configured=True)
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_hub_mac.py", line 269, in test_scan_ticket_fields
    lines = self.diagnostics('scan')
            ^^^^^^^^^^^^^^^^^^^^^^^^
  File "/src/tests/test_hub_mac.py", line 120, in diagnostics
    self.assertTrue(secret.encode() not in logs, 'barcode, signature, key or MAC in logs')
AssertionError: False is not true : barcode, signature, key or MAC in logs

======================================================================
FAIL: test_unconfigured_line_ticket_fields (__main__.HubMac.test_unconfigured_line_ticket_fields)
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_hub_mac.py", line 429, in test_unconfigured_line_ticket_fields
    lines = self.diagnostics('scan')
            ^^^^^^^^^^^^^^^^^^^^^^^^
  File "/src/tests/test_hub_mac.py", line 120, in diagnostics
    self.assertTrue(secret.encode() not in logs, 'barcode, signature, key or MAC in logs')
AssertionError: False is not true : barcode, signature, key or MAC in logs

----------------------------------------------------------------------
Ran 19 tests in 0.294s

FAILED (failures=12)


0% tests passed, 1 tests failed out of 1

Total Test time (real) =   0.33 sec

The following tests FAILED:
	 14 - hub_mac (Failed)
Errors while running CTest
```

```text
Test project /src/build/debug
    Start 14: hub_mac
1/1 Test #14: hub_mac ..........................   Passed    0.32 sec

100% tests passed, 0 tests failed out of 1

Total Test time (real) =   0.32 sec
```
