# Offline offset test, 2026-10-15

- Run by: Noah Williams (first block); Mateo Rossi (second block)
- Commit: `44b98078412923ad2ae04c01fc6890f11b04fbca` (`test(gated): show that offline uploads stop after the journal shrinks`) for the first block; `396122509bcd70acf4dd07ee57b7d40c3fd5c464` (`fix(gated): start offline uploads again when the journal shrinks or is replaced`) for the second block
- Commands, from the repository root: `ctest --preset debug -R "^offline_offset$" --output-on-failure`; in the build container after `./scripts/dev.sh build debug`, first on the test commit, then on the fix
- Output: First block: the run on the test commit (exit status 8). Second block: the run on the fix.

The output lines are shown as printed.
输出各行照原样列出。

```text
Test project /src/build/debug
    Start 37: offline_offset
1/1 Test #37: offline_offset ...................***Failed   17.88 sec
FF
======================================================================
FAIL: test_replaced (__main__.OfflineOffset.test_replaced)
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_offline_offset.py", line 141, in test_replaced
    self.exercise(replaced=True)
  File "/src/tests/test_offline_offset.py", line 129, in exercise
    wait_for(lambda: new_id in report_ids(),
  File "/src/tests/test_offline_offset.py", line 23, in wait_for
    raise AssertionError(message)
AssertionError: new offline admission did not reach the hub

======================================================================
FAIL: test_truncated_in_place (__main__.OfflineOffset.test_truncated_in_place)
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_offline_offset.py", line 144, in test_truncated_in_place
    self.exercise(replaced=False)
  File "/src/tests/test_offline_offset.py", line 129, in exercise
    wait_for(lambda: new_id in report_ids(),
  File "/src/tests/test_offline_offset.py", line 23, in wait_for
    raise AssertionError(message)
AssertionError: new offline admission did not reach the hub

----------------------------------------------------------------------
Ran 2 tests in 17.849s

FAILED (failures=2)


0% tests passed, 1 tests failed out of 1

Total Test time (real) =  17.89 sec

The following tests FAILED:
	 37 - offline_offset (Failed)
Errors while running CTest
```

```text
Test project /src/build/debug
    Start 37: offline_offset
1/1 Test #37: offline_offset ...................   Passed   27.05 sec

100% tests passed, 0 tests failed out of 1

Total Test time (real) =  27.06 sec
```
