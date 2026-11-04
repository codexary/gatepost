# UDP scan test, 2026-08-26

- Run by: Noah Williams
- Commit: `6817407b79f0b70babfa71393539d74e4255dd73` (`fix(udp): keep a receive window per gate and reject truncated datagrams`)
- Commands, from the repository root: `ctest --preset debug -R "^udp_scan$" --output-on-failure`; in the build container after `cmake --preset debug && cmake --build --preset debug`
- Output: the output of `ctest`.

The output lines are shown as printed.
输出各行照原样列出。

```text
Test project /src/build/debug
    Start 25: udp_scan
1/1 Test #25: udp_scan .........................   Passed    1.09 sec

100% tests passed, 0 tests failed out of 1

Total Test time (real) =   1.09 sec
```
