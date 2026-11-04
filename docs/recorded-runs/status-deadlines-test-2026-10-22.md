# Gate port deadlines test, 2026-10-22

- Run by: Noah Williams
- Commit: `b7d339787c1663fa894a357ddceff0a5014f08b2` (`test(gate-hub): show that silent connections on the gate port hold every worker`) for the first block; `0aef66fab22a8704df11527afd1e1ae5342c6de1` (`fix(gate-hub): put deadlines on gate-port handshakes, reads and writes`) for the second block
- Commands, from the repository root: `ctest --preset debug -R "^gate_port_deadlines$" -V`; in the build container after `./scripts/dev.sh build debug`, first on the test commit, then on the fix
- Output: First block: the run on the test commit. Second block: the run on the fix.

The output lines are shown as printed.
输出各行照原样列出。

```text
UpdateCTestConfiguration  from :/src/DartConfiguration.tcl
UpdateCTestConfiguration  from :/src/build/debug/DartConfiguration.tcl
Test project /src/build/debug
Constructing a list of tests
Done constructing a list of tests
Updating test list for fixtures
Added 0 tests to meet fixture requirements
Checking test dependency graph...
Checking test dependency graph end
test 18
    Start 18: gate_port_deadlines

18: Test command: /usr/bin/python3.11 "/src/tests/test_gate_port_deadlines.py" "/src/build/debug/gate-hub"
18: Working Directory: /src/build/debug
18: Test timeout computed to be: 60
18: case=tcp_only held=8 workers=8 served=no waited_s=3.0 limit_s=3
18: case=after_handshake held=8 workers=8 served=no waited_s=13.0 limit_s=13
18: result: idle connections held every worker in 2 of 2 cases
1/1 Test #18: gate_port_deadlines ..............   Passed   16.18 sec

The following tests passed:
	gate_port_deadlines

100% tests passed, 0 tests failed out of 1

Total Test time (real) =  16.19 sec
```

```text
UpdateCTestConfiguration  from :/src/DartConfiguration.tcl
UpdateCTestConfiguration  from :/src/build/debug/DartConfiguration.tcl
Test project /src/build/debug
Constructing a list of tests
Done constructing a list of tests
Updating test list for fixtures
Added 0 tests to meet fixture requirements
Checking test dependency graph...
Checking test dependency graph end
test 18
    Start 18: gate_port_deadlines

18: Test command: /usr/bin/python3.11 "/src/tests/test_gate_port_deadlines.py" "/src/build/debug/gate-hub"
18: Working Directory: /src/build/debug
18: Test timeout computed to be: 60
18: case=tcp_only held=8 workers=8 served=yes waited_s=1.0 limit_s=3
18: case=after_handshake held=8 workers=8 served=yes waited_s=10.0 limit_s=13
18: result: the gate was served in 2 of 2 cases
1/1 Test #18: gate_port_deadlines ..............   Passed   11.16 sec

The following tests passed:
	gate_port_deadlines

100% tests passed, 0 tests failed out of 1

Total Test time (real) =  11.16 sec
```
