# Protocol test, 2026-08-13

- Run by: Mateo Rossi
- Commit: `c6737a0bc222d9cc158e2985f5570f83e5904bd1` (`feat(protocol): buffer frames and serve binary gate RPC`)
- Commands, from the repository root: `ctest --preset debug -R "^protocol$" --output-on-failure`; in the build container after `cmake --preset debug && cmake --build --preset debug`
- Output: the output of `ctest`.

The output lines are shown as printed.
输出各行照原样列出。

```text
Test project /src/build/debug
    Start 3: protocol
1/1 Test #3: protocol .........................   Passed    0.00 sec

100% tests passed, 0 tests failed out of 1

Total Test time (real) =   0.00 sec
```
