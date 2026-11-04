# Uplink watch test, 2026-10-08

- Run by: Noah Williams
- Commit: `44a0e9224e814fac30be40fa85481d29356a0b57` (`test(lab): show the uplink watcher switching on every lost probe`) for the first block; `c14b242ce49ae4c0ed685a2c3dc8ada35dca9313` (`fix(lab): switch uplinks only after consecutive probe failures and successes`) for the second block
- Commands, from the repository root: `ctest --preset debug -R "^uplink_watch$" --output-on-failure`; in the build container after `./scripts/dev.sh build debug`, first on the test commit, then on the fix
- Output: First block: the run on the test commit (exit status 8). Second block: the run on the fix.

The output lines are shown as printed.
输出各行照原样列出。

```text
Test project /src/build/debug
    Start 3: uplink_watch
1/1 Test #3: uplink_watch .....................***Failed    0.04 sec
ok: watcher exits successfully
ok: exactly ten checks run
FAIL: no switch after the first failure (expected [], got [1:route:4g 1:log:4g ])
FAIL: no switch after the lone success (expected [], got [2:route:fibre 2:log:fibre ])
FAIL: no switch during the next two failures (expected [], got [3:route:4g 3:log:4g ])
FAIL: 4G route deletion at check 5 only (expected [5 ], got [1 3 ])
FAIL: state=4g log at check 5 only (expected [5 ], got [1 3 ])
FAIL: no return during the first four successes (expected [], got [6:route:fibre 6:log:fibre ])
FAIL: fibre route restoration at check 10 only (expected [10 ], got [2 6 ])
FAIL: state=fibre log at check 10 only (expected [10 ], got [2 6 ])
FAIL: exactly two route switches (expected [2], got [4])
FAIL: exactly two logged switches (expected [2], got [4])
result: 10 assertions failed


0% tests passed, 1 tests failed out of 1

Total Test time (real) =   0.05 sec

The following tests FAILED:
	  3 - uplink_watch (Failed)
Errors while running CTest
```

```text
Test project /src/build/debug
    Start 3: uplink_watch
1/1 Test #3: uplink_watch .....................   Passed    0.11 sec

100% tests passed, 0 tests failed out of 1

Total Test time (real) =   0.12 sec
```
