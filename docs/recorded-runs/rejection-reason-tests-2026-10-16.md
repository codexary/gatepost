# Rejection reason tests, 2026-10-16

- Run by: Mateo Rossi
- Commit: `b049ce98acea340eecc358b9625a9ccc775ffc7b` (`test(gated): expect a reason for every rejected ticket`) for the first block; `717ae0035f5578fbb18f4803b10ae02a479f9ba6` (`feat(gated): log the reason a ticket is rejected`) for the second block
- Commands, from the repository root: `ctest --preset debug -R "^signed_gate_logs$" --output-on-failure`; in the build container after `./scripts/dev.sh build debug`, first on the test commit, then on the fix
- Output: First block: the run on the test commit (exit status 8). Second block: the run on the fix.

The output lines are shown as printed.
输出各行照原样列出。

```text
Test project /src/build/debug
    Start 17: signed_gate_logs
1/1 Test #17: signed_gate_logs .................***Failed    0.50 sec
test_accept_and_maximum_ticket_id (__main__.RejectionLogs.test_accept_and_maximum_ticket_id) ... 
  test_accept_and_maximum_ticket_id (__main__.RejectionLogs.test_accept_and_maximum_ticket_id) (assertion='decision LOG fields') ... FAIL
  test_accept_and_maximum_ticket_id (__main__.RejectionLogs.test_accept_and_maximum_ticket_id) (assertion='no signatures, keys or signed barcodes', channel='decision LOG') ... FAIL
test_already_used_unreachable_hub (__main__.RejectionLogs.test_already_used_unreachable_hub) ... 
  test_already_used_unreachable_hub (__main__.RejectionLogs.test_already_used_unreachable_hub) (assertion='one exact scan line per rejection; none for ACCEPT') ... FAIL
  test_already_used_unreachable_hub (__main__.RejectionLogs.test_already_used_unreachable_hub) (assertion='decision LOG fields') ... FAIL
  test_already_used_unreachable_hub (__main__.RejectionLogs.test_already_used_unreachable_hub) (assertion='no signatures, keys or signed barcodes', channel='decision LOG') ... FAIL
test_already_used_without_hub (__main__.RejectionLogs.test_already_used_without_hub) ... 
  test_already_used_without_hub (__main__.RejectionLogs.test_already_used_without_hub) (assertion='one exact scan line per rejection; none for ACCEPT') ... FAIL
  test_already_used_without_hub (__main__.RejectionLogs.test_already_used_without_hub) (assertion='decision LOG fields') ... FAIL
  test_already_used_without_hub (__main__.RejectionLogs.test_already_used_without_hub) (assertion='no signatures, keys or signed barcodes', channel='decision LOG') ... FAIL
test_event_mismatch (__main__.RejectionLogs.test_event_mismatch) ... 
  test_event_mismatch (__main__.RejectionLogs.test_event_mismatch) (assertion='one exact scan line per rejection; none for ACCEPT') ... FAIL
  test_event_mismatch (__main__.RejectionLogs.test_event_mismatch) (assertion='decision LOG fields') ... FAIL
  test_event_mismatch (__main__.RejectionLogs.test_event_mismatch) (assertion='no signatures, keys or signed barcodes', channel='decision LOG') ... FAIL
test_hub_rejected (__main__.RejectionLogs.test_hub_rejected) ... 
  test_hub_rejected (__main__.RejectionLogs.test_hub_rejected) (assertion='one exact scan line per rejection; none for ACCEPT') ... FAIL
  test_hub_rejected (__main__.RejectionLogs.test_hub_rejected) (assertion='decision LOG fields') ... FAIL
  test_hub_rejected (__main__.RejectionLogs.test_hub_rejected) (assertion='no signatures, keys or signed barcodes', channel='decision LOG') ... FAIL
test_malformed (__main__.RejectionLogs.test_malformed) ... 
  test_malformed (__main__.RejectionLogs.test_malformed) (assertion='one exact scan line per rejection; none for ACCEPT') ... FAIL
  test_malformed (__main__.RejectionLogs.test_malformed) (assertion='decision LOG fields') ... FAIL
  test_malformed (__main__.RejectionLogs.test_malformed) (assertion='one exact scan line per rejection; none for ACCEPT', case='GP1|season1|event7') ... FAIL
  test_malformed (__main__.RejectionLogs.test_malformed) (assertion='decision LOG fields', case='GP1|season1|event7') ... FAIL
  test_malformed (__main__.RejectionLogs.test_malformed) (assertion='no signatures, keys or signed barcodes', channel='decision LOG', case='GP1|season1|event7') ... FAIL
  test_malformed (__main__.RejectionLogs.test_malformed) (assertion='one exact scan line per rejection; none for ACCEPT', case='GP1|season1|event7|ticket') ... FAIL
  test_malformed (__main__.RejectionLogs.test_malformed) (assertion='decision LOG fields', case='GP1|season1|event7|ticket') ... FAIL
  test_malformed (__main__.RejectionLogs.test_malformed) (assertion='no signatures, keys or signed barcodes', channel='decision LOG', case='GP1|season1|event7|ticket') ... FAIL
  test_malformed (__main__.RejectionLogs.test_malformed) (assertion='one exact scan line per rejection; none for ACCEPT', case='GP1|season1|event7|ZZZZZZ') ... FAIL
  test_malformed (__main__.RejectionLogs.test_malformed) (assertion='decision LOG fields', case='GP1|season1|event7|ZZZZZZ') ... FAIL
  test_malformed (__main__.RejectionLogs.test_malformed) (assertion='no signatures, keys or signed barcodes', channel='decision LOG', case='GP1|season1|event7|ZZZZZZ') ... FAIL
  test_malformed (__main__.RejectionLogs.test_malformed) (assertion='one exact scan line per rejection; none for ACCEPT', case='GP1|season1|event7|ticket') ... FAIL
  test_malformed (__main__.RejectionLogs.test_malformed) (assertion='decision LOG fields', case='GP1|season1|event7|ticket') ... FAIL
  test_malformed (__main__.RejectionLogs.test_malformed) (assertion='no signatures, keys or signed barcodes', channel='decision LOG', case='GP1|season1|event7|ticket') ... FAIL
test_not_in_list (__main__.RejectionLogs.test_not_in_list) ... 
  test_not_in_list (__main__.RejectionLogs.test_not_in_list) (assertion='one exact scan line per rejection; none for ACCEPT') ... FAIL
  test_not_in_list (__main__.RejectionLogs.test_not_in_list) (assertion='decision LOG fields') ... FAIL
  test_not_in_list (__main__.RejectionLogs.test_not_in_list) (assertion='no signatures, keys or signed barcodes', channel='decision LOG') ... FAIL
test_rejection_diagnostic_follows_output (__main__.RejectionLogs.test_rejection_diagnostic_follows_output) ... FAIL
test_signature_invalid (__main__.RejectionLogs.test_signature_invalid) ... 
  test_signature_invalid (__main__.RejectionLogs.test_signature_invalid) (assertion='one exact scan line per rejection; none for ACCEPT', ticket='ticket42') ... FAIL
  test_signature_invalid (__main__.RejectionLogs.test_signature_invalid) (assertion='decision LOG fields', ticket='ticket42') ... FAIL
  test_signature_invalid (__main__.RejectionLogs.test_signature_invalid) (assertion='no signatures, keys or signed barcodes', channel='decision LOG', ticket='ticket42') ... FAIL
  test_signature_invalid (__main__.RejectionLogs.test_signature_invalid) (assertion='one exact scan line per rejection; none for ACCEPT', ticket='ticket43') ... FAIL
  test_signature_invalid (__main__.RejectionLogs.test_signature_invalid) (assertion='decision LOG fields', ticket='ticket43') ... FAIL
  test_signature_invalid (__main__.RejectionLogs.test_signature_invalid) (assertion='no signatures, keys or signed barcodes', channel='decision LOG', ticket='ticket43') ... FAIL
  test_signature_invalid (__main__.RejectionLogs.test_signature_invalid) (assertion='one exact scan line per rejection; none for ACCEPT', ticket='ticket42') ... FAIL
  test_signature_invalid (__main__.RejectionLogs.test_signature_invalid) (assertion='decision LOG fields', ticket='ticket42') ... FAIL
  test_signature_invalid (__main__.RejectionLogs.test_signature_invalid) (assertion='no signatures, keys or signed barcodes', channel='decision LOG', ticket='ticket42') ... FAIL
test_unsigned_reasons_and_unchanged_log (__main__.RejectionLogs.test_unsigned_reasons_and_unchanged_log) ... 
  test_unsigned_reasons_and_unchanged_log (__main__.RejectionLogs.test_unsigned_reasons_and_unchanged_log) (assertion='one exact scan line per rejection; none for ACCEPT') ... FAIL
  test_unsigned_reasons_and_unchanged_log (__main__.RejectionLogs.test_unsigned_reasons_and_unchanged_log) (assertion='one exact scan line per rejection; none for ACCEPT') ... FAIL
test_unsigned_signed_format_diagnostic (__main__.RejectionLogs.test_unsigned_signed_format_diagnostic) ... FAIL

======================================================================
FAIL: test_accept_and_maximum_ticket_id (__main__.RejectionLogs.test_accept_and_maximum_ticket_id) (assertion='decision LOG fields')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 148, in check
    self.assertTrue(decision_log.splitlines() == [f'{field} result={decision}'
AssertionError: False is not true : signed decision LOG must use ticket ids, legacy codes or byte lengths

======================================================================
FAIL: test_accept_and_maximum_ticket_id (__main__.RejectionLogs.test_accept_and_maximum_ticket_id) (assertion='no signatures, keys or signed barcodes', channel='decision LOG')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 156, in check
    self.assertTrue(all(value not in contents for value in sensitive),
AssertionError: False is not true : logs must not contain key material or usable signed tickets

======================================================================
FAIL: test_already_used_unreachable_hub (__main__.RejectionLogs.test_already_used_unreachable_hub) (assertion='one exact scan line per rejection; none for ACCEPT')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 143, in check
    self.assertEqual(lines, [f'level=INFO event=scan gate={GATE} {field} '
AssertionError: Lists differ: [] != ['level=INFO event=scan gate=gate-logs tic[43 chars]sed']

Second list contains 1 additional elements.
First extra element 0:
'level=INFO event=scan gate=gate-logs ticket=ticket42 result=REJECT reason=already_used'

- []
+ ['level=INFO event=scan gate=gate-logs ticket=ticket42 result=REJECT '
+  'reason=already_used']

======================================================================
FAIL: test_already_used_unreachable_hub (__main__.RejectionLogs.test_already_used_unreachable_hub) (assertion='decision LOG fields')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 148, in check
    self.assertTrue(decision_log.splitlines() == [f'{field} result={decision}'
AssertionError: False is not true : signed decision LOG must use ticket ids, legacy codes or byte lengths

======================================================================
FAIL: test_already_used_unreachable_hub (__main__.RejectionLogs.test_already_used_unreachable_hub) (assertion='no signatures, keys or signed barcodes', channel='decision LOG')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 156, in check
    self.assertTrue(all(value not in contents for value in sensitive),
AssertionError: False is not true : logs must not contain key material or usable signed tickets

======================================================================
FAIL: test_already_used_without_hub (__main__.RejectionLogs.test_already_used_without_hub) (assertion='one exact scan line per rejection; none for ACCEPT')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 143, in check
    self.assertEqual(lines, [f'level=INFO event=scan gate={GATE} {field} '
AssertionError: Lists differ: [] != ['level=INFO event=scan gate=gate-logs tic[43 chars]sed']

Second list contains 1 additional elements.
First extra element 0:
'level=INFO event=scan gate=gate-logs ticket=ticket42 result=REJECT reason=already_used'

- []
+ ['level=INFO event=scan gate=gate-logs ticket=ticket42 result=REJECT '
+  'reason=already_used']

======================================================================
FAIL: test_already_used_without_hub (__main__.RejectionLogs.test_already_used_without_hub) (assertion='decision LOG fields')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 148, in check
    self.assertTrue(decision_log.splitlines() == [f'{field} result={decision}'
AssertionError: False is not true : signed decision LOG must use ticket ids, legacy codes or byte lengths

======================================================================
FAIL: test_already_used_without_hub (__main__.RejectionLogs.test_already_used_without_hub) (assertion='no signatures, keys or signed barcodes', channel='decision LOG')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 156, in check
    self.assertTrue(all(value not in contents for value in sensitive),
AssertionError: False is not true : logs must not contain key material or usable signed tickets

======================================================================
FAIL: test_event_mismatch (__main__.RejectionLogs.test_event_mismatch) (assertion='one exact scan line per rejection; none for ACCEPT')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 143, in check
    self.assertEqual(lines, [f'level=INFO event=scan gate={GATE} {field} '
AssertionError: Lists differ: [] != ['level=INFO event=scan gate=gate-logs tic[45 chars]tch']

Second list contains 1 additional elements.
First extra element 0:
'level=INFO event=scan gate=gate-logs ticket=ticket42 result=REJECT reason=event_mismatch'

- []
+ ['level=INFO event=scan gate=gate-logs ticket=ticket42 result=REJECT '
+  'reason=event_mismatch']

======================================================================
FAIL: test_event_mismatch (__main__.RejectionLogs.test_event_mismatch) (assertion='decision LOG fields')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 148, in check
    self.assertTrue(decision_log.splitlines() == [f'{field} result={decision}'
AssertionError: False is not true : signed decision LOG must use ticket ids, legacy codes or byte lengths

======================================================================
FAIL: test_event_mismatch (__main__.RejectionLogs.test_event_mismatch) (assertion='no signatures, keys or signed barcodes', channel='decision LOG')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 156, in check
    self.assertTrue(all(value not in contents for value in sensitive),
AssertionError: False is not true : logs must not contain key material or usable signed tickets

======================================================================
FAIL: test_hub_rejected (__main__.RejectionLogs.test_hub_rejected) (assertion='one exact scan line per rejection; none for ACCEPT')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 143, in check
    self.assertEqual(lines, [f'level=INFO event=scan gate={GATE} {field} '
AssertionError: Lists differ: [] != ['level=INFO event=scan gate=gate-logs tic[133 chars]ted']

Second list contains 2 additional elements.
First extra element 0:
'level=INFO event=scan gate=gate-logs ticket=ticket42 result=REJECT reason=hub_rejected'

- []
+ ['level=INFO event=scan gate=gate-logs ticket=ticket42 result=REJECT '
+  'reason=hub_rejected',
+  'level=INFO event=scan gate=gate-logs ticket=ticket42 result=REJECT '
+  'reason=hub_rejected']

======================================================================
FAIL: test_hub_rejected (__main__.RejectionLogs.test_hub_rejected) (assertion='decision LOG fields')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 148, in check
    self.assertTrue(decision_log.splitlines() == [f'{field} result={decision}'
AssertionError: False is not true : signed decision LOG must use ticket ids, legacy codes or byte lengths

======================================================================
FAIL: test_hub_rejected (__main__.RejectionLogs.test_hub_rejected) (assertion='no signatures, keys or signed barcodes', channel='decision LOG')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 156, in check
    self.assertTrue(all(value not in contents for value in sensitive),
AssertionError: False is not true : logs must not contain key material or usable signed tickets

======================================================================
FAIL: test_malformed (__main__.RejectionLogs.test_malformed) (assertion='one exact scan line per rejection; none for ACCEPT')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 143, in check
    self.assertEqual(lines, [f'level=INFO event=scan gate={GATE} {field} '
AssertionError: Lists differ: [] != ['level=INFO event=scan gate=gate-logs tic[47 chars]med']

Second list contains 1 additional elements.
First extra element 0:
'level=INFO event=scan gate=gate-logs ticket=GP-000000000000 result=REJECT reason=malformed'

- []
+ ['level=INFO event=scan gate=gate-logs ticket=GP-000000000000 result=REJECT '
+  'reason=malformed']

======================================================================
FAIL: test_malformed (__main__.RejectionLogs.test_malformed) (assertion='decision LOG fields')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 148, in check
    self.assertTrue(decision_log.splitlines() == [f'{field} result={decision}'
AssertionError: False is not true : signed decision LOG must use ticket ids, legacy codes or byte lengths

======================================================================
FAIL: test_malformed (__main__.RejectionLogs.test_malformed) (assertion='one exact scan line per rejection; none for ACCEPT', case='GP1|season1|event7')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 143, in check
    self.assertEqual(lines, [f'level=INFO event=scan gate={GATE} {field} '
AssertionError: Lists differ: [] != ['level=INFO event=scan gate=gate-logs len[34 chars]med']

Second list contains 1 additional elements.
First extra element 0:
'level=INFO event=scan gate=gate-logs length=18 result=REJECT reason=malformed'

- []
+ ['level=INFO event=scan gate=gate-logs length=18 result=REJECT '
+  'reason=malformed']

======================================================================
FAIL: test_malformed (__main__.RejectionLogs.test_malformed) (assertion='decision LOG fields', case='GP1|season1|event7')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 148, in check
    self.assertTrue(decision_log.splitlines() == [f'{field} result={decision}'
AssertionError: False is not true : signed decision LOG must use ticket ids, legacy codes or byte lengths

======================================================================
FAIL: test_malformed (__main__.RejectionLogs.test_malformed) (assertion='no signatures, keys or signed barcodes', channel='decision LOG', case='GP1|season1|event7')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 156, in check
    self.assertTrue(all(value not in contents for value in sensitive),
AssertionError: False is not true : logs must not contain key material or usable signed tickets

======================================================================
FAIL: test_malformed (__main__.RejectionLogs.test_malformed) (assertion='one exact scan line per rejection; none for ACCEPT', case='GP1|season1|event7|ticket')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 143, in check
    self.assertEqual(lines, [f'level=INFO event=scan gate={GATE} {field} '
AssertionError: Lists differ: [] != ['level=INFO event=scan gate=gate-logs len[35 chars]med']

Second list contains 1 additional elements.
First extra element 0:
'level=INFO event=scan gate=gate-logs length=160 result=REJECT reason=malformed'

- []
+ ['level=INFO event=scan gate=gate-logs length=160 result=REJECT '
+  'reason=malformed']

======================================================================
FAIL: test_malformed (__main__.RejectionLogs.test_malformed) (assertion='decision LOG fields', case='GP1|season1|event7|ticket')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 148, in check
    self.assertTrue(decision_log.splitlines() == [f'{field} result={decision}'
AssertionError: False is not true : signed decision LOG must use ticket ids, legacy codes or byte lengths

======================================================================
FAIL: test_malformed (__main__.RejectionLogs.test_malformed) (assertion='no signatures, keys or signed barcodes', channel='decision LOG', case='GP1|season1|event7|ticket')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 156, in check
    self.assertTrue(all(value not in contents for value in sensitive),
AssertionError: False is not true : logs must not contain key material or usable signed tickets

======================================================================
FAIL: test_malformed (__main__.RejectionLogs.test_malformed) (assertion='one exact scan line per rejection; none for ACCEPT', case='GP1|season1|event7|ZZZZZZ')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 143, in check
    self.assertEqual(lines, [f'level=INFO event=scan gate={GATE} {field} '
AssertionError: Lists differ: [] != ['level=INFO event=scan gate=gate-logs len[35 chars]med']

Second list contains 1 additional elements.
First extra element 0:
'level=INFO event=scan gate=gate-logs length=215 result=REJECT reason=malformed'

- []
+ ['level=INFO event=scan gate=gate-logs length=215 result=REJECT '
+  'reason=malformed']

======================================================================
FAIL: test_malformed (__main__.RejectionLogs.test_malformed) (assertion='decision LOG fields', case='GP1|season1|event7|ZZZZZZ')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 148, in check
    self.assertTrue(decision_log.splitlines() == [f'{field} result={decision}'
AssertionError: False is not true : signed decision LOG must use ticket ids, legacy codes or byte lengths

======================================================================
FAIL: test_malformed (__main__.RejectionLogs.test_malformed) (assertion='no signatures, keys or signed barcodes', channel='decision LOG', case='GP1|season1|event7|ZZZZZZ')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 156, in check
    self.assertTrue(all(value not in contents for value in sensitive),
AssertionError: False is not true : logs must not contain key material or usable signed tickets

======================================================================
FAIL: test_malformed (__main__.RejectionLogs.test_malformed) (assertion='one exact scan line per rejection; none for ACCEPT', case='GP1|season1|event7|ticket')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 143, in check
    self.assertEqual(lines, [f'level=INFO event=scan gate={GATE} {field} '
AssertionError: Lists differ: [] != ['level=INFO event=scan gate=gate-logs len[35 chars]med']

Second list contains 1 additional elements.
First extra element 0:
'level=INFO event=scan gate=gate-logs length=159 result=REJECT reason=malformed'

- []
+ ['level=INFO event=scan gate=gate-logs length=159 result=REJECT '
+  'reason=malformed']

======================================================================
FAIL: test_malformed (__main__.RejectionLogs.test_malformed) (assertion='decision LOG fields', case='GP1|season1|event7|ticket')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 148, in check
    self.assertTrue(decision_log.splitlines() == [f'{field} result={decision}'
AssertionError: False is not true : signed decision LOG must use ticket ids, legacy codes or byte lengths

======================================================================
FAIL: test_malformed (__main__.RejectionLogs.test_malformed) (assertion='no signatures, keys or signed barcodes', channel='decision LOG', case='GP1|season1|event7|ticket')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 156, in check
    self.assertTrue(all(value not in contents for value in sensitive),
AssertionError: False is not true : logs must not contain key material or usable signed tickets

======================================================================
FAIL: test_not_in_list (__main__.RejectionLogs.test_not_in_list) (assertion='one exact scan line per rejection; none for ACCEPT')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 143, in check
    self.assertEqual(lines, [f'level=INFO event=scan gate={GATE} {field} '
AssertionError: Lists differ: [] != ['level=INFO event=scan gate=gate-logs tic[42 chars]ist']

Second list contains 1 additional elements.
First extra element 0:
'level=INFO event=scan gate=gate-logs ticket=unlisted result=REJECT reason=not_in_list'

- []
+ ['level=INFO event=scan gate=gate-logs ticket=unlisted result=REJECT '
+  'reason=not_in_list']

======================================================================
FAIL: test_not_in_list (__main__.RejectionLogs.test_not_in_list) (assertion='decision LOG fields')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 148, in check
    self.assertTrue(decision_log.splitlines() == [f'{field} result={decision}'
AssertionError: False is not true : signed decision LOG must use ticket ids, legacy codes or byte lengths

======================================================================
FAIL: test_not_in_list (__main__.RejectionLogs.test_not_in_list) (assertion='no signatures, keys or signed barcodes', channel='decision LOG')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 156, in check
    self.assertTrue(all(value not in contents for value in sensitive),
AssertionError: False is not true : logs must not contain key material or usable signed tickets

======================================================================
FAIL: test_rejection_diagnostic_follows_output (__main__.RejectionLogs.test_rejection_diagnostic_follows_output)
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 226, in test_rejection_diagnostic_follows_output
    self.assertEqual(len(lines), 2)
AssertionError: 1 != 2

======================================================================
FAIL: test_signature_invalid (__main__.RejectionLogs.test_signature_invalid) (assertion='one exact scan line per rejection; none for ACCEPT', ticket='ticket42')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 143, in check
    self.assertEqual(lines, [f'level=INFO event=scan gate={GATE} {field} '
AssertionError: Lists differ: [] != ['level=INFO event=scan gate=gate-logs tic[48 chars]lid']

Second list contains 1 additional elements.
First extra element 0:
'level=INFO event=scan gate=gate-logs ticket=ticket42 result=REJECT reason=signature_invalid'

- []
+ ['level=INFO event=scan gate=gate-logs ticket=ticket42 result=REJECT '
+  'reason=signature_invalid']

======================================================================
FAIL: test_signature_invalid (__main__.RejectionLogs.test_signature_invalid) (assertion='decision LOG fields', ticket='ticket42')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 148, in check
    self.assertTrue(decision_log.splitlines() == [f'{field} result={decision}'
AssertionError: False is not true : signed decision LOG must use ticket ids, legacy codes or byte lengths

======================================================================
FAIL: test_signature_invalid (__main__.RejectionLogs.test_signature_invalid) (assertion='no signatures, keys or signed barcodes', channel='decision LOG', ticket='ticket42')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 156, in check
    self.assertTrue(all(value not in contents for value in sensitive),
AssertionError: False is not true : logs must not contain key material or usable signed tickets

======================================================================
FAIL: test_signature_invalid (__main__.RejectionLogs.test_signature_invalid) (assertion='one exact scan line per rejection; none for ACCEPT', ticket='ticket43')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 143, in check
    self.assertEqual(lines, [f'level=INFO event=scan gate={GATE} {field} '
AssertionError: Lists differ: [] != ['level=INFO event=scan gate=gate-logs tic[48 chars]lid']

Second list contains 1 additional elements.
First extra element 0:
'level=INFO event=scan gate=gate-logs ticket=ticket43 result=REJECT reason=signature_invalid'

- []
+ ['level=INFO event=scan gate=gate-logs ticket=ticket43 result=REJECT '
+  'reason=signature_invalid']

======================================================================
FAIL: test_signature_invalid (__main__.RejectionLogs.test_signature_invalid) (assertion='decision LOG fields', ticket='ticket43')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 148, in check
    self.assertTrue(decision_log.splitlines() == [f'{field} result={decision}'
AssertionError: False is not true : signed decision LOG must use ticket ids, legacy codes or byte lengths

======================================================================
FAIL: test_signature_invalid (__main__.RejectionLogs.test_signature_invalid) (assertion='no signatures, keys or signed barcodes', channel='decision LOG', ticket='ticket43')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 156, in check
    self.assertTrue(all(value not in contents for value in sensitive),
AssertionError: False is not true : logs must not contain key material or usable signed tickets

======================================================================
FAIL: test_signature_invalid (__main__.RejectionLogs.test_signature_invalid) (assertion='one exact scan line per rejection; none for ACCEPT', ticket='ticket42')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 143, in check
    self.assertEqual(lines, [f'level=INFO event=scan gate={GATE} {field} '
AssertionError: Lists differ: [] != ['level=INFO event=scan gate=gate-logs tic[48 chars]lid']

Second list contains 1 additional elements.
First extra element 0:
'level=INFO event=scan gate=gate-logs ticket=ticket42 result=REJECT reason=signature_invalid'

- []
+ ['level=INFO event=scan gate=gate-logs ticket=ticket42 result=REJECT '
+  'reason=signature_invalid']

======================================================================
FAIL: test_signature_invalid (__main__.RejectionLogs.test_signature_invalid) (assertion='decision LOG fields', ticket='ticket42')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 148, in check
    self.assertTrue(decision_log.splitlines() == [f'{field} result={decision}'
AssertionError: False is not true : signed decision LOG must use ticket ids, legacy codes or byte lengths

======================================================================
FAIL: test_signature_invalid (__main__.RejectionLogs.test_signature_invalid) (assertion='no signatures, keys or signed barcodes', channel='decision LOG', ticket='ticket42')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 156, in check
    self.assertTrue(all(value not in contents for value in sensitive),
AssertionError: False is not true : logs must not contain key material or usable signed tickets

======================================================================
FAIL: test_unsigned_reasons_and_unchanged_log (__main__.RejectionLogs.test_unsigned_reasons_and_unchanged_log) (assertion='one exact scan line per rejection; none for ACCEPT')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 143, in check
    self.assertEqual(lines, [f'level=INFO event=scan gate={GATE} {field} '
AssertionError: Lists differ: [] != ['level=INFO event=scan gate=gate-logs tic[226 chars]med']

Second list contains 3 additional elements.
First extra element 0:
'level=INFO event=scan gate=gate-logs ticket=GP-000000000000 result=REJECT reason=already_used'

- []
+ ['level=INFO event=scan gate=gate-logs ticket=GP-000000000000 result=REJECT '
+  'reason=already_used',
+  'level=INFO event=scan gate=gate-logs ticket=GP-000000000001 result=REJECT '
+  'reason=not_in_list',
+  'level=INFO event=scan gate=gate-logs length=6 result=REJECT reason=malformed']

======================================================================
FAIL: test_unsigned_reasons_and_unchanged_log (__main__.RejectionLogs.test_unsigned_reasons_and_unchanged_log) (assertion='one exact scan line per rejection; none for ACCEPT')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 143, in check
    self.assertEqual(lines, [f'level=INFO event=scan gate={GATE} {field} '
AssertionError: Lists differ: [] != ['level=INFO event=scan gate=gate-logs tic[50 chars]ted']

Second list contains 1 additional elements.
First extra element 0:
'level=INFO event=scan gate=gate-logs ticket=GP-000000000000 result=REJECT reason=hub_rejected'

- []
+ ['level=INFO event=scan gate=gate-logs ticket=GP-000000000000 result=REJECT '
+  'reason=hub_rejected']

======================================================================
FAIL: test_unsigned_signed_format_diagnostic (__main__.RejectionLogs.test_unsigned_signed_format_diagnostic)
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate_logs.py", line 219, in test_unsigned_signed_format_diagnostic
    self.assertEqual(lines, [f'level=INFO event=scan gate={GATE} '
AssertionError: Lists differ: [] != ['level=INFO event=scan gate=gate-logs tic[40 chars]med']

Second list contains 1 additional elements.
First extra element 0:
'level=INFO event=scan gate=gate-logs ticket=ticket43 result=REJECT reason=malformed'

- []
+ ['level=INFO event=scan gate=gate-logs ticket=ticket43 result=REJECT '
+  'reason=malformed']

----------------------------------------------------------------------
Ran 11 tests in 0.472s

FAILED (failures=44)


0% tests passed, 1 tests failed out of 1

Total Test time (real) =   0.50 sec

The following tests FAILED:
	 17 - signed_gate_logs (Failed)
Errors while running CTest
```

```text
Test project /src/build/debug
    Start 17: signed_gate_logs
1/1 Test #17: signed_gate_logs .................   Passed    0.55 sec

100% tests passed, 0 tests failed out of 1

Total Test time (real) =   0.55 sec
```
