# Protocol test, 2026-08-12

- Run by: Noah Williams
- Commit: `216ba4a48dc86d83a4caa5c6ca4dfc42b9723957` (`test(libgate): expose split TCP frame failure`)
- Commands, from the repository root: `ctest --preset debug -R "^protocol$" --output-on-failure`; in the build container after `cmake --preset debug && cmake --build --preset debug`
- Output: the output of `ctest` (exit status 8).

The output lines are shown as printed.
输出各行照原样列出。

```text
Test project /src/build/debug
    Start 3: protocol
1/1 Test #3: protocol .........................***Failed    0.00 sec
/src/tests/test_protocol.c:17:split_frame:FAIL: Expected 0 Was -1

-----------------------
1 Tests 1 Failures 0 Ignored 
FAIL


0% tests passed, 1 tests failed out of 1

Total Test time (real) =   0.00 sec

The following tests FAILED:
	  3 - protocol (Failed)
Errors while running CTest
```
