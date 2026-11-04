# Ticket reply count test, 2026-10-28

- Run by: Ben Carter
- Commit: `7bf0dec2428eb3596f208239ddf3f7f51b60dd8e` (`fix(gate-hub): count only completed ticket replies`)
- Commands, from the repository root: `ctest --preset debug -R "^ticket_reply_count$" -V`; in the build container after `./scripts/dev.sh build debug`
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
test 41
    Start 41: ticket_reply_count

41: Test command: /usr/bin/python3.11 "/src/tests/test_ticket_reply_count.py" "/src/build/debug/gate-hub-test"
41: Working Directory: /src/build/debug
41: Test timeout computed to be: 60
41: list size: 200000 tickets (3200000 bytes)
41: Content-Length: 3200000
41: aborted client body bytes: 0
41: tickets deltas: {'200': 1, '206': 0, '304': 0, '400': 0, '403': 0, '404': 0, '405': 0, '416': 0, '500': 0, '503': 0, 'incomplete': 1}
41: case: pass: hub_alive=True
41: result: an aborted ticket reply is counted as incomplete
1/1 Test #41: ticket_reply_count ...............   Passed    0.61 sec

The following tests passed:
	ticket_reply_count

100% tests passed, 0 tests failed out of 1

Total Test time (real) =   0.61 sec
```
