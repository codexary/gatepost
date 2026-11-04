# Status deadline test, 2026-09-08

- Run by: Noah Williams
- Commit: `67ee07cc4f3d55cd62824159cfd9cb506fcad90c` (`test(gate-hub): expose status requests stuck behind a silent client`)
- Commands, from the repository root: `ctest --preset debug -R "^status_deadline$" --output-on-failure`; in the build container after `cmake --preset debug && cmake --build --preset debug`
- Output: the output of `ctest` (exit status 8).

The output lines are shown as printed.
输出各行照原样列出。

```text
Test project /src/build/debug
    Start 32: status_deadline
1/1 Test #32: status_deadline ..................***Failed   26.49 sec
silent_client status=None waited_s=5.0
stalled_reader status=None waited_s=5.0
slow_reader status=None waited_s=15.0
normal_client status=HTTP/1.1 200 OK content_length=16000000 received=16000000 seconds=0.0
hub_timeout_events=0 held_s=
Traceback (most recent call last):
  File "/src/tests/test_status_deadline.py", line 135, in <module>
    assert not failures, failures
AssertionError: ['a silent client held the listener', 'a client that stopped reading held the listener', 'a slow reader was not cut at the connection deadline', 'expected 3 status_client timeouts, the last at 10 s, saw []']


0% tests passed, 1 tests failed out of 1

Total Test time (real) =  26.50 sec

The following tests FAILED:
	 32 - status_deadline (Failed)
Errors while running CTest
```
