# Signed gate test, 2026-10-13

- Run by: Mateo Rossi
- Commit: `abca77e2a44449cec7c9555fb4aac2b3e897a7e9` (`test(gated): describe how a gate with public keys treats signed barcodes`)
- Commands, from the repository root: `ctest --preset debug -R "^signed_gate$" --output-on-failure`; in the build container after `./scripts/dev.sh build debug`
- Output: the output of `ctest` (exit status 8).

The output lines are shown as printed.
输出各行照原样列出。

```text
Test project /src/build/debug
    Start 12: signed_gate
1/1 Test #12: signed_gate ......................***Failed    2.12 sec
test_01_valid_ticket (__main__.SignedGate.test_01_valid_ticket) ... FAIL
test_02_uppercase_signature (__main__.SignedGate.test_02_uppercase_signature) ... ok
test_03_changed_signed_message (__main__.SignedGate.test_03_changed_signed_message) ... ok
test_04_other_event (__main__.SignedGate.test_04_other_event) ... ok
test_05_key_transition (__main__.SignedGate.test_05_key_transition) ... 
  test_05_key_transition (__main__.SignedGate.test_05_key_transition) (key='second key') ... FAIL
test_06_mapped_list_fails_before_scanning (__main__.SignedGate.test_06_mapped_list_fails_before_scanning) ... FAIL

======================================================================
FAIL: test_01_valid_ticket (__main__.SignedGate.test_01_valid_ticket)
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate.py", line 71, in test_01_valid_ticket
    self.assertEqual(self.scan(self.valid, self.one_key), (0, 'ACCEPT\n'))
AssertionError: Tuples differ: (0, 'REJECT\n') != (0, 'ACCEPT\n')

First differing element 1:
'REJECT\n'
'ACCEPT\n'

- (0, 'REJECT\n')
+ (0, 'ACCEPT\n')

======================================================================
FAIL: test_05_key_transition (__main__.SignedGate.test_05_key_transition) (key='second key')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate.py", line 86, in test_05_key_transition
    self.assertEqual(self.scan(barcode, self.both_keys), (0, expected))
AssertionError: Tuples differ: (0, 'REJECT\n') != (0, 'ACCEPT\n')

First differing element 1:
'REJECT\n'
'ACCEPT\n'

- (0, 'REJECT\n')
+ (0, 'ACCEPT\n')

======================================================================
FAIL: test_06_mapped_list_fails_before_scanning (__main__.SignedGate.test_06_mapped_list_fails_before_scanning)
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_signed_gate.py", line 108, in test_06_mapped_list_fails_before_scanning
    self.assertTrue(exited and process.returncode != 0 and stdout == '' and len(matches) == 1,
AssertionError: False is not true : (False, 0, '', '')

----------------------------------------------------------------------
Ran 6 tests in 2.088s

FAILED (failures=3)


0% tests passed, 1 tests failed out of 1

Total Test time (real) =   2.12 sec

The following tests FAILED:
	 12 - signed_gate (Failed)
Errors while running CTest
```
