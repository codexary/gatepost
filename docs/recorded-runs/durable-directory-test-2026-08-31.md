# Durable directory test, 2026-08-31

- Run by: Noah Williams
- Commit: `911304b8752d69219178eab4b083af6a438952ca` (`fix(admission): sync new logs and deduplicate durable reports`) for the first block; `3f29eb9512cb1970f7000f10cf1ab3f1aafc16e1` (`fix(storage): sync the directory after creating or replacing durable files`) for the second block
- Commands, from the repository root: `ctest --preset debug -R "fsync$" --output-on-failure`; in the build container after `./scripts/dev.sh build debug`, first with the tests of the second commit above and the directory `fsync` calls not yet added, then on the second commit
- Output: First block: the run before the directory `fsync` calls; all five tests fail. Second block: the run on the fix.

Only some of the output lines are shown.
只列出部分输出行。

```text
0% tests passed, 5 tests failed out of 5
```

```text
Test project /src/build/debug
    Start 27: offline_fsync
1/5 Test #27: offline_fsync ....................   Passed    0.12 sec
    Start 28: report_fsync
2/5 Test #28: report_fsync .....................   Passed    0.09 sec
    Start 29: alert_state_fsync
3/5 Test #29: alert_state_fsync ................   Passed    0.05 sec
    Start 30: ticket_install_fsync
4/5 Test #30: ticket_install_fsync .............   Passed    0.55 sec
    Start 31: hub_sync_fsync
5/5 Test #31: hub_sync_fsync ...................   Passed    0.57 sec

100% tests passed, 0 tests failed out of 5

Total Test time (real) =   1.39 sec
```
