# Offline refusal test, 2026-10-16

- Run by: Noah Williams (first block); Mateo Rossi (second block)
- Commit: `45d09aeefdbe0014f56c3faeb58928cea9b2fc40` (`test(gated): expect a log line when the hub refuses an offline report`) for the first block; `0760319cadc7d994becf4d80ca316dd579b650dc` (`fix(gated): log when the hub refuses an offline report`) for the second block
- Commands, from the repository root: `ctest --preset debug -R "^offline_refusal$" --output-on-failure`; in the build container after `./scripts/dev.sh build debug`, first on the test commit, then on the fix
- Output: First block: the run on the test commit (exit status 8). Second block: the run on the fix.

Log lines omit the leading `time=` field.
日志省去行首的 `time=` 字段。

```text
Test project /src/build/debug
    Start 39: offline_refusal
1/1 Test #39: offline_refusal ..................***Failed   10.30 sec
FF
======================================================================
FAIL: test_old_journal_refusal (__main__.OfflineRefusal.test_old_journal_refusal) (check='first refusal is logged')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_offline_refusal.py", line 87, in test_old_journal_refusal
    wait_for(lambda: bool(refusal_lines()),
  File "/src/tests/test_offline_offset.py", line 23, in wait_for
    raise AssertionError(message)
AssertionError: gate did not log the refused report

======================================================================
FAIL: test_old_journal_refusal (__main__.OfflineRefusal.test_old_journal_refusal) (check='retries keep exactly one diagnostic')
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_offline_refusal.py", line 95, in test_old_journal_refusal
    self.assertEqual(len(refusal_lines()), 1, errors.read_text())
AssertionError: 0 != 1 : level=WARN event=ticket_fetch state=failed http=0 curl=37


----------------------------------------------------------------------
Ran 1 test in 10.264s

FAILED (failures=2)


0% tests passed, 1 tests failed out of 1

Total Test time (real) =  10.31 sec

The following tests FAILED:
	 39 - offline_refusal (Failed)
Errors while running CTest
```

```text
Test project /src/build/debug
    Start 39: offline_refusal
1/1 Test #39: offline_refusal ..................   Passed    7.44 sec

100% tests passed, 0 tests failed out of 1

Total Test time (real) =   7.45 sec
```
