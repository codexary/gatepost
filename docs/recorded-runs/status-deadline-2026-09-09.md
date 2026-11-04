# Status deadline test, 2026-09-09

- Run by: Noah Williams
- Commit: `d2e936b10c735d74d4759ba4ec390d48664172c3` (`fix(gate-hub): give every status connection a deadline`)
- Commands, from the repository root: `ctest --preset debug -R "^status_deadline$" --output-on-failure -V`; in the build container after `./scripts/dev.sh build debug`
- Output: the output of `ctest`.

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
test 32
    Start 32: status_deadline

32: Test command: /usr/bin/python3.11 "/src/tests/test_status_deadline.py" "/src/build/debug/gate-hub"
32: Working Directory: /src/build/debug
32: Test timeout computed to be: 10000000
32: silent_client status=HTTP/1.1 200 OK waited_s=1.8
32: stalled_reader status=HTTP/1.1 200 OK waited_s=1.5
32: slow_reader status=HTTP/1.1 200 OK waited_s=9.5
32: normal_client status=HTTP/1.1 200 OK content_length=16000000 received=16000000 seconds=0.0
32: hub_timeout_events=3 held_s=2.0,2.0,10.0
1/1 Test #32: status_deadline ..................   Passed   14.40 sec

The following tests passed:
	status_deadline

100% tests passed, 0 tests failed out of 1

Total Test time (real) =  14.41 sec
```
