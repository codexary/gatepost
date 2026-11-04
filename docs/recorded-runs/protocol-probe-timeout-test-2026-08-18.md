# Protocol probe timeout test, 2026-08-18

- Run by: Noah Williams
- Commit: `00bff0fda59f22119030cee7cb3ac9810980651c` (`fix(hub): bound protocol detection to 100 milliseconds`)
- Commands, from the repository root: `ctest --preset debug -R "^protocol_probe_timeout$" --output-on-failure`; in the build container after `cmake --preset debug && cmake --build --preset debug`
- Output: the output of `ctest`.

The output lines are shown as printed.
输出各行照原样列出。

```text
Test project /src/build/debug
    Start 24: protocol_probe_timeout
1/1 Test #24: protocol_probe_timeout ...........   Passed    0.13 sec

100% tests passed, 0 tests failed out of 1

Total Test time (real) =   0.13 sec
```
