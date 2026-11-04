# ARP watch test, 2026-09-23

- Run by: Noah Williams
- Commit: `777cfd67eef34378fe4ec9cdb42080eb64f4228b` (`feat(gated): log another device answering ARP for the gate's address`)
- Commands, from the repository root: `ctest --preset debug -R "^arp_watch$" --output-on-failure -V`; in the build container after `./scripts/dev.sh build debug`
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
test 7
    Start 7: arp_watch

7: Test command: /src/build/debug/test_arp_watch
7: Working Directory: /src/build/debug
7: Test timeout computed to be: 10000000
7: /src/tests/test_arp_watch.c:90:announcement_claims_own_address:PASS
7: /src/tests/test_arp_watch.c:91:request_for_another_target_claims_own_address:PASS
7: /src/tests/test_arp_watch.c:92:reply_claims_own_address:PASS
7: /src/tests/test_arp_watch.c:93:own_mac_is_not_a_conflict:PASS
7: /src/tests/test_arp_watch.c:94:request_for_own_address_is_not_a_conflict:PASS
7: /src/tests/test_arp_watch.c:95:truncated_payload_is_not_a_conflict:PASS
7: /src/tests/test_arp_watch.c:96:other_arp_formats_are_not_conflicts:PASS
7: /src/tests/test_arp_watch.c:97:same_mac_is_reported_every_ten_seconds:PASS
7: /src/tests/test_arp_watch.c:98:different_mac_is_reported_immediately:PASS
7: 
7: -----------------------
7: 9 Tests 0 Failures 0 Ignored 
7: OK
1/1 Test #7: arp_watch ........................   Passed    0.00 sec

The following tests passed:
	arp_watch

100% tests passed, 0 tests failed out of 1

Total Test time (real) =   0.01 sec
```
