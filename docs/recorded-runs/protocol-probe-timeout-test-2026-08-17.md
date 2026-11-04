# Protocol probe timeout test, 2026-08-17

- Run by: Noah Williams
- Commit: `7f71a71fe062a41598f67082d8cd9f8a51b330f7` (`test(hub): expose worker starvation from partial protocol probes`)
- Commands, from the repository root: `ctest --preset debug -R "^protocol_probe_timeout$" --output-on-failure`; in the build container after `cmake --preset debug && cmake --build --preset debug`
- Output: the output of `ctest` (exit status 8).

The output lines are shown as printed.
输出各行照原样列出。

```text
Test project /src/build/debug
    Start 24: protocol_probe_timeout
1/1 Test #24: protocol_probe_timeout ...........***Failed    0.35 sec
Traceback (most recent call last):
  File "/src/tests/test_probe_timeout.py", line 44, in <module>
    header = exact(gate, 16)
             ^^^^^^^^^^^^^^^
  File "/src/tests/test_probe_timeout.py", line 16, in exact
    block = peer.recv(length - len(chunks))
            ^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^
TimeoutError: timed out


0% tests passed, 1 tests failed out of 1

Total Test time (real) =   0.36 sec

The following tests FAILED:
	 24 - protocol_probe_timeout (Failed)
Errors while running CTest
```
