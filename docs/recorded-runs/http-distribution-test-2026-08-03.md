# HTTP distribution test, 2026-08-03

- Run by: Noah Williams
- Commit: `43efa92b2c0124966709efb68daf9051012e67a5` (`test(http): expose integrity, install, and metrics gaps`)
- Commands, from the repository root: `ctest --preset debug -R http_distribution --output-on-failure`; in the build container after `cmake --preset debug && cmake --build --preset debug`, right after the whole-suite run in the 2026-08-03 section of `test-suite-runs.md`
- Output: the output of `ctest` (exit status 8).

The output lines are shown as printed.
输出各行照原样列出。

```text
Test project /src/build/debug
    Start 20: http_distribution
1/1 Test #20: http_distribution ................***Failed    0.05 sec
Traceback (most recent call last):
  File "/src/tests/test_http.py", line 58, in <module>
    digest = next(line.split(b': ', 1)[1] for line in head.split(b'\r\n')
             ^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^
StopIteration


0% tests passed, 1 tests failed out of 1

Total Test time (real) =   0.05 sec

The following tests FAILED:
	 20 - http_distribution (Failed)
Errors while running CTest
```
