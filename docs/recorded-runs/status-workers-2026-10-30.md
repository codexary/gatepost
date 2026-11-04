# Status port workers test, 2026-10-30

- Run by: Noah Williams
- Commit: `1785db215db8bd93b09a11bec37a68b8a96e8d27` (`test(gate-hub): show one stalled client holds the TLS status port for every gate`) for the first block; `240c86545b3a3851549b1fe55c0019ec7065dafb` (`fix(gate-hub): serve the TLS status port from four workers`) for the second block
- Commands, from the repository root: `ctest --preset debug -R "^status_tls_workers$" -V`; in the build container after `./scripts/dev.sh build debug`, first on the test commit, then on the fix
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
test 66
    Start 66: status_tls_workers

66: Test command: /usr/bin/python3.11 "/src/tests/test_status_tls_workers.py" "/src/build/debug/gate-hub"
66: Working Directory: /src/build/debug
66: Test timeout computed to be: 120
66: baseline: 8444 /status 0.046 s
66: result: 8444 /status got no reply within 5 s behind one client that stopped reading
66: baseline: 8444 /status 0.045 s
66: stalled readers sending: 1 of 3
66: result: 8444 /status got no reply within 5 s behind three clients that stopped reading
66: baseline: 8444 /status 0.046 s
66: stalled readers sending: 1 of 4
66: result: connection beyond the queue was not closed within 1 s
66: result: queue-full refusals not counted
66: level=WARN event=status_client state=handshake_failed reason=protocol peer=127.0.0.1
66: level=WARN event=status_client state=handshake_failed reason=protocol peer=127.0.0.1
66: level=WARN event=status_client state=handshake_failed reason=protocol peer=127.0.0.1
1/1 Test #66: status_tls_workers ...............   Passed   14.78 sec

The following tests passed:
	status_tls_workers

100% tests passed, 0 tests failed out of 1

Total Test time (real) =  14.78 sec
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
test 66
    Start 66: status_tls_workers

66: Test command: /usr/bin/python3.11 "/src/tests/test_status_tls_workers.py" "/src/build/debug/gate-hub"
66: Working Directory: /src/build/debug
66: Test timeout computed to be: 120
66: baseline: 8444 /status 0.042 s
66: result: ok 8444 answered within 300 ms while one client stopped reading
66: baseline: 8444 /status 0.041 s
66: stalled readers sending: 3 of 3
66: result: ok 8444 answered within 300 ms while three clients stopped reading
66: baseline: 8444 /status 0.043 s
66: stalled readers sending: 4 of 4
66: result: ok connection beyond the queue closed at once
66: result: ok queue-full refusals counted
66: level=WARN event=status_queue state=full peer=127.0.0.1
66: level=WARN event=status_client state=handshake_failed reason=protocol peer=127.0.0.1
1/1 Test #66: status_tls_workers ...............   Passed    1.35 sec

The following tests passed:
	status_tls_workers

100% tests passed, 0 tests failed out of 1

Total Test time (real) =   1.36 sec
```
