# Hub TLS test, 2026-10-19

- Run by: Ben Carter
- Commit: `02b76a4453c86704674207d00cbbcdc3600f06af` (`feat(gate-hub): accept device certificates on the gate port`)
- Commands, from the repository root: `ctest --preset debug -R "^hub_tls$" --output-on-failure`; in the build container after `./scripts/dev.sh build debug`
- Output: the output of `ctest`.

The output lines are shown as printed.
输出各行照原样列出。

```text
Test project /src/build/debug
    Start 15: hub_tls
1/1 Test #15: hub_tls ..........................   Passed    0.71 sec

100% tests passed, 0 tests failed out of 1

Total Test time (real) =   0.72 sec
```
