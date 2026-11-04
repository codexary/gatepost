# Ticket budget test, 2026-10-13

- Run by: Mateo Rossi
- Commit: `c4e22f6ba6ab9942a1566b454e6525f754fd130c` (`feat(libgate): accept barcodes up to 511 bytes for signed tickets`)
- Commands, from the repository root: `ctest --preset debug -R "^ticket_budget$" -V`; in the build container after `cmake --preset debug && cmake --build --preset debug`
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
test 9
    Start 9: ticket_budget

9: Test command: /src/build/debug/test_ticket_budget
9: Working Directory: /src/build/debug
9: Test timeout computed to be: 10000000
9: /src/tests/test_ticket_budget.c:73:crlf_arena_counts_all_allocated_bytes:PASS
9: /src/tests/test_ticket_budget.c:74:empty_list_counts_its_slot:PASS
9: 
9: -----------------------
9: 2 Tests 0 Failures 0 Ignored 
9: OK
1/1 Test #9: ticket_budget ....................   Passed    0.00 sec

The following tests passed:
	ticket_budget

100% tests passed, 0 tests failed out of 1

Total Test time (real) =   0.00 sec
```
