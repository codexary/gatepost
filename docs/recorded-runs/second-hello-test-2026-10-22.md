# Second HELLO test, 2026-10-22

- Run by: Ben Carter
- Commit: `a97412949722b3c00931776e01f956fd5181e808` (`test(gate-hub): show that a second HELLO renames the connection's gate`) for the first block; `ded9843dfd126deab9e17f9f022916727a257211` (`fix(gate-hub): check every HELLO against the device certificate`) for the second block
- Commands, from the repository root: `ctest --preset debug -R "^second_hello$" -V`; in the build container after `./scripts/dev.sh build debug`, first on the test commit, then on the fix
- Output: First block: the run on the test commit. Second block: the run on the fix.

Only some of the output lines are shown.
只列出部分输出行。

```text
19: case=same_gate passed
19: right_after_hello /metrics: gatepost_connected_gates{gate="gate2"} 1
19: reply: type=8 payload=b'OK'
1/1 Test #19: second_hello .....................   Passed    0.22 sec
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
test 19
    Start 19: second_hello

19: Test command: /usr/bin/python3.11 "/src/tests/test_second_hello.py" "/src/build/debug/gate-hub"
19: Working Directory: /src/build/debug
19: Test timeout computed to be: 40
19: case=same_gate passed
19: reply: no frame; EOF
19: result: a second HELLO for another gate was refused
1/1 Test #19: second_hello .....................   Passed    0.22 sec

The following tests passed:
	second_hello

100% tests passed, 0 tests failed out of 1

Total Test time (real) =   0.22 sec
```
