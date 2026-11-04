# Season list reload tests, 2026-10-30

- Run by: Noah Williams
- Commit: `6c0f1d3356e34aa8a553ae8fb0c5931b567be756` (`test(gate-hub): show a ticket only in the synced season list is rejected`) for the first block; `591cfcc5a35b3ec6d9fb252b5c96d4ff439838db` (`fix(gate-hub): decide with and serve the verified season list`) for the second block
- Commands, from the repository root: `ctest --preset debug -R "^hub_(season_reload|served_list|tickets_send_change)$" -V`, then `ctest --preset debug -R "^hub_(season_reload|served_list|tickets_send_change|sync_stale_etag|season_fsync)$" -V`; in the build container after `./scripts/dev.sh build debug`; the first on the test commit, the second on the fix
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
test 35
    Start 35: hub_season_reload

35: Test command: /usr/bin/python3.11 "/src/tests/test_hub_season_reload.py" "/src/build/debug/gate-hub-test" "/src/build/debug/ticket_sign"
35: Working Directory: /src/build/debug
35: Test timeout computed to be: 90
35: result: season-only ticket still rejected 10 s after a successful sync (successes=1)
1/3 Test #35: hub_season_reload ................   Passed   12.29 sec
test 36
    Start 36: hub_served_list

36: Test command: /usr/bin/python3.11 "/src/tests/test_hub_served_list.py" "/src/build/debug/gate-hub-test" "/src/build/debug/ticket_sign"
36: Working Directory: /src/build/debug
36: Test timeout computed to be: 40
36: result: /tickets served the changed file while the hub decides with the list it loaded
36: result: ok decisions use the loaded list
2/3 Test #36: hub_served_list ..................   Passed    0.09 sec
test 37
    Start 37: hub_tickets_send_change

37: Test command: /usr/bin/python3.11 "/src/tests/test_hub_tickets_send_change.py" "/src/build/debug/gate-hub-test" "/src/build/debug/ticket_sign"
37: Working Directory: /src/build/debug
37: Test timeout computed to be: 240
37: result: grown file: sent 1048576 bytes beyond Content-Length 21473706
37: result: shrunk file: sent 10736690 of 21473706 body bytes and counted the reply as 200
3/3 Test #37: hub_tickets_send_change ..........   Passed    2.40 sec

The following tests passed:
	hub_season_reload
	hub_served_list
	hub_tickets_send_change

100% tests passed, 0 tests failed out of 3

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
test 35
    Start 35: hub_season_reload

35: Test command: /usr/bin/python3.11 "/src/tests/test_hub_season_reload.py" "/src/build/debug/gate-hub-test" "/src/build/debug/ticket_sign"
35: Working Directory: /src/build/debug
35: Test timeout computed to be: 90
35: result: ok season ticket reloaded
35: result: ok season ticket used once
35: result: ok used mark carried
35: result: ok /tickets serves the season list
1/5 Test #35: hub_season_reload ................   Passed    2.16 sec
test 37
    Start 37: hub_served_list

37: Test command: /usr/bin/python3.11 "/src/tests/test_hub_served_list.py" "/src/build/debug/gate-hub-test" "/src/build/debug/ticket_sign"
37: Working Directory: /src/build/debug
37: Test timeout computed to be: 40
37: result: ok /tickets serves the list the hub decides with
37: result: ok decisions use the loaded list
2/5 Test #37: hub_served_list ..................   Passed    0.10 sec
test 38
    Start 38: hub_tickets_send_change

38: Test command: /usr/bin/python3.11 "/src/tests/test_hub_tickets_send_change.py" "/src/build/debug/gate-hub-test" "/src/build/debug/ticket_sign"
38: Working Directory: /src/build/debug
38: Test timeout computed to be: 240
38: result: ok grown file: sent the loaded list
38: result: ok shrunk file: sent the loaded list
3/5 Test #38: hub_tickets_send_change ..........   Passed    2.45 sec
test 51
    Start 51: hub_sync_stale_etag

51: Test command: /usr/bin/python3.11 "/src/tests/test_hub_sync_stale_etag.py" "/src/build/debug/hub-sync"
51: Working Directory: /src/build/debug
51: Test timeout computed to be: 20
4/5 Test #51: hub_sync_stale_etag ..............   Passed    0.55 sec
test 64
    Start 64: hub_season_fsync

64: Test command: /usr/bin/python3.11 "/src/tests/test_hub_season_fsync.py" "/src/build/debug/gate-hub-test"
64: Working Directory: /src/build/debug
64: Test timeout computed to be: 30
5/5 Test #64: hub_season_fsync .................   Passed    0.57 sec

The following tests passed:
	hub_season_reload
	hub_served_list
	hub_tickets_send_change
	hub_sync_stale_etag
	hub_season_fsync

100% tests passed, 0 tests failed out of 5

Total Test time (real) =   5.84 sec
```
