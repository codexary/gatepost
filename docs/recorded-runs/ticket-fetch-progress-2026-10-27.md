# Ticket fetch progress test, 2026-10-27

- Run by: Mateo Rossi
- Commit: `fb2117df9221634527e5de4df3707a4cec138a01` (`test(gated): expect a stalled list download to say how far it got`) for the first block; `bc5dc08816878c7e508a372d11ceb2f4875db718` (`fix(gated): log the phase and bytes of a failed list download`) for the second block
- Commands, from the repository root: `ctest --preset debug -R "^ticket_fetch_progress$" -V`; in the build container after `./scripts/dev.sh build debug`, first on the test commit, then on the fix
- Output: First block: the run on the test commit. Second block: the run on the fix.

Log lines omit the leading `time=` field.
日志省去行首的 `time=` 字段。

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
    Start 18: ticket_fetch_progress

18: Test command: /usr/bin/python3.11 "/src/tests/test_ticket_fetch_progress.py" "/src/build/debug/gated"
18: Working Directory: /src/build/debug
18: Test timeout computed to be: 60
18: case body_stall: fails as today: saw only the current ordered fields
18:   level=WARN event=ticket_fetch state=failed http=200 curl=28 reason=timeout
18: case handshake_stall: fails as today: saw only the current ordered fields
18:   level=WARN event=ticket_fetch state=failed http=0 curl=28 reason=timeout
18: result: stalled list downloads do not say how far they got
1/1 Test #18: ticket_fetch_progress ............   Passed    0.80 sec

The following tests passed:
	ticket_fetch_progress

100% tests passed, 0 tests failed out of 1

Total Test time (real) =   0.81 sec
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
    Start 18: ticket_fetch_progress

18: Test command: /usr/bin/python3.11 "/src/tests/test_ticket_fetch_progress.py" "/src/build/debug/gated"
18: Working Directory: /src/build/debug
18: Test timeout computed to be: 60
18: case body_stall: pass: saw the expected ordered fields
18:   level=WARN event=ticket_fetch state=failed http=200 curl=28 reason=timeout phase=body received=4096 expected=65536
18: case handshake_stall: pass: saw the expected ordered fields
18:   level=WARN event=ticket_fetch state=failed http=0 curl=28 reason=timeout phase=tls received=0 expected=unknown
18: result: stalled list downloads say how far they got
1/1 Test #18: ticket_fetch_progress ............   Passed    0.80 sec

The following tests passed:
	ticket_fetch_progress

100% tests passed, 0 tests failed out of 1

Total Test time (real) =   0.80 sec
```
