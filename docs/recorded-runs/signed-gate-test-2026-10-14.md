# Signed gate test, 2026-10-14

- Run by: Mateo Rossi
- Commit: `742a13a7646b1e091eb9c11f89c3002bcabe1b67` (`feat(gated): verify signed barcodes and their event before admission`)
- Commands, from the repository root: `ctest --preset debug -R "^signed_gate$" --output-on-failure`; in the build container after `./scripts/dev.sh build debug`
- Output: the output of `ctest`.

The output lines are shown as printed.
输出各行照原样列出。

```text
Test project /src/build/debug
    Start 13: signed_gate
1/1 Test #13: signed_gate ......................   Passed    0.17 sec

100% tests passed, 0 tests failed out of 1

Total Test time (real) =   0.17 sec
```
