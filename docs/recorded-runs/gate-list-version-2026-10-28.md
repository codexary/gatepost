# Gate list version, 2026-10-28

- Run by: Ben Carter
- Commit: `15b289ceeb8021fe64127e9a4ba49a58fe0b4e5b` (`feat(gated,gate-hub): report each gate's installed list version in its heartbeat`)
- Commands, from the repository root: `ctest --preset debug -R "^gate_list_version$" -V`, then `docker compose -f lab/compose.yaml exec hub curl -s -H 'Host: hub.venue.lan' http://10.77.20.10:8081/metrics`; `ctest` in the build container after `./scripts/dev.sh build debug`; the metrics from a fresh venue lab once all four gates had installed their lists
- Output: the output of `ctest`, then the hub's metrics page.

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
test 44
    Start 44: gate_list_version

44: Test command: /usr/bin/python3.11 "/src/tests/test_gate_list_version.py" "/src/build/debug/gated-test" "/src/build/debug/gate-hub-test"
44: Working Directory: /src/build/debug
44: Test timeout computed to be: 90
1/1 Test #44: gate_list_version ................   Passed   22.59 sec

The following tests passed:
	gate_list_version

100% tests passed, 0 tests failed out of 1

Total Test time (real) =  22.60 sec
# HELP gatepost_scans_total Hub scan decisions.
# TYPE gatepost_scans_total counter
gatepost_scans_total{gate="unknown",result="accept"} 0
gatepost_scans_total{gate="unknown",result="reject_used"} 0
gatepost_scans_total{gate="unknown",result="reject_unknown"} 0
gatepost_scans_total{gate="unknown",result="error"} 0
gatepost_scans_total{gate="gate1",result="accept"} 0
gatepost_scans_total{gate="gate1",result="reject_used"} 0
gatepost_scans_total{gate="gate1",result="reject_unknown"} 0
gatepost_scans_total{gate="gate1",result="error"} 0
gatepost_scans_total{gate="gate2",result="accept"} 0
gatepost_scans_total{gate="gate2",result="reject_used"} 0
gatepost_scans_total{gate="gate2",result="reject_unknown"} 0
gatepost_scans_total{gate="gate2",result="error"} 0
gatepost_scans_total{gate="north1",result="accept"} 0
gatepost_scans_total{gate="north1",result="reject_used"} 0
gatepost_scans_total{gate="north1",result="reject_unknown"} 0
gatepost_scans_total{gate="north1",result="error"} 0
gatepost_scans_total{gate="north2",result="accept"} 0
gatepost_scans_total{gate="north2",result="reject_used"} 0
gatepost_scans_total{gate="north2",result="reject_unknown"} 0
gatepost_scans_total{gate="north2",result="error"} 0
# HELP gatepost_decision_seconds Hub decision latency.
# TYPE gatepost_decision_seconds histogram
gatepost_decision_seconds_bucket{gate="unknown",le="0.001"} 0
gatepost_decision_seconds_bucket{gate="unknown",le="0.005"} 0
gatepost_decision_seconds_bucket{gate="unknown",le="0.01"} 0
gatepost_decision_seconds_bucket{gate="unknown",le="0.025"} 0
gatepost_decision_seconds_bucket{gate="unknown",le="0.05"} 0
gatepost_decision_seconds_bucket{gate="unknown",le="0.1"} 0
gatepost_decision_seconds_bucket{gate="unknown",le="0.3"} 0
gatepost_decision_seconds_bucket{gate="unknown",le="+Inf"} 0
gatepost_decision_seconds_sum{gate="unknown"} 0
gatepost_decision_seconds_count{gate="unknown"} 0
gatepost_decision_seconds_bucket{gate="gate1",le="0.001"} 0
gatepost_decision_seconds_bucket{gate="gate1",le="0.005"} 0
gatepost_decision_seconds_bucket{gate="gate1",le="0.01"} 0
gatepost_decision_seconds_bucket{gate="gate1",le="0.025"} 0
gatepost_decision_seconds_bucket{gate="gate1",le="0.05"} 0
gatepost_decision_seconds_bucket{gate="gate1",le="0.1"} 0
gatepost_decision_seconds_bucket{gate="gate1",le="0.3"} 0
gatepost_decision_seconds_bucket{gate="gate1",le="+Inf"} 0
gatepost_decision_seconds_sum{gate="gate1"} 0
gatepost_decision_seconds_count{gate="gate1"} 0
gatepost_decision_seconds_bucket{gate="gate2",le="0.001"} 0
gatepost_decision_seconds_bucket{gate="gate2",le="0.005"} 0
gatepost_decision_seconds_bucket{gate="gate2",le="0.01"} 0
gatepost_decision_seconds_bucket{gate="gate2",le="0.025"} 0
gatepost_decision_seconds_bucket{gate="gate2",le="0.05"} 0
gatepost_decision_seconds_bucket{gate="gate2",le="0.1"} 0
gatepost_decision_seconds_bucket{gate="gate2",le="0.3"} 0
gatepost_decision_seconds_bucket{gate="gate2",le="+Inf"} 0
gatepost_decision_seconds_sum{gate="gate2"} 0
gatepost_decision_seconds_count{gate="gate2"} 0
gatepost_decision_seconds_bucket{gate="north1",le="0.001"} 0
gatepost_decision_seconds_bucket{gate="north1",le="0.005"} 0
gatepost_decision_seconds_bucket{gate="north1",le="0.01"} 0
gatepost_decision_seconds_bucket{gate="north1",le="0.025"} 0
gatepost_decision_seconds_bucket{gate="north1",le="0.05"} 0
gatepost_decision_seconds_bucket{gate="north1",le="0.1"} 0
gatepost_decision_seconds_bucket{gate="north1",le="0.3"} 0
gatepost_decision_seconds_bucket{gate="north1",le="+Inf"} 0
gatepost_decision_seconds_sum{gate="north1"} 0
gatepost_decision_seconds_count{gate="north1"} 0
gatepost_decision_seconds_bucket{gate="north2",le="0.001"} 0
gatepost_decision_seconds_bucket{gate="north2",le="0.005"} 0
gatepost_decision_seconds_bucket{gate="north2",le="0.01"} 0
gatepost_decision_seconds_bucket{gate="north2",le="0.025"} 0
gatepost_decision_seconds_bucket{gate="north2",le="0.05"} 0
gatepost_decision_seconds_bucket{gate="north2",le="0.1"} 0
gatepost_decision_seconds_bucket{gate="north2",le="0.3"} 0
gatepost_decision_seconds_bucket{gate="north2",le="+Inf"} 0
gatepost_decision_seconds_sum{gate="north2"} 0
gatepost_decision_seconds_count{gate="north2"} 0
# HELP gatepost_connected_gates Gates with an open hub connection.
# TYPE gatepost_connected_gates gauge
gatepost_connected_gates{gate="unknown"} 0
gatepost_connected_gates{gate="gate1"} 0
gatepost_connected_gates{gate="gate2"} 0
gatepost_connected_gates{gate="north1"} 0
gatepost_connected_gates{gate="north2"} 0
# HELP gatepost_connected_gates_count Number of connected gates.
# TYPE gatepost_connected_gates_count gauge
gatepost_connected_gates_count 0
# HELP gatepost_last_stats_age_seconds Seconds since each gate's last STATS.
# TYPE gatepost_last_stats_age_seconds gauge
gatepost_last_stats_age_seconds{gate="gate1"} 0
gatepost_last_stats_age_seconds{gate="gate2"} 0
gatepost_last_stats_age_seconds{gate="north1"} 0
gatepost_last_stats_age_seconds{gate="north2"} 0
# HELP gatepost_gate_list_status Gate list relative to the active hub list.
# TYPE gatepost_gate_list_status gauge
gatepost_gate_list_status{gate="unknown",status="current"} 0
gatepost_gate_list_status{gate="unknown",status="stale"} 0
gatepost_gate_list_status{gate="unknown",status="unknown"} 1
gatepost_gate_list_status{gate="gate1",status="current"} 1
gatepost_gate_list_status{gate="gate1",status="stale"} 0
gatepost_gate_list_status{gate="gate1",status="unknown"} 0
gatepost_gate_list_status{gate="gate2",status="current"} 1
gatepost_gate_list_status{gate="gate2",status="stale"} 0
gatepost_gate_list_status{gate="gate2",status="unknown"} 0
gatepost_gate_list_status{gate="north1",status="current"} 1
gatepost_gate_list_status{gate="north1",status="stale"} 0
gatepost_gate_list_status{gate="north1",status="unknown"} 0
gatepost_gate_list_status{gate="north2",status="current"} 1
gatepost_gate_list_status{gate="north2",status="stale"} 0
gatepost_gate_list_status{gate="north2",status="unknown"} 0
# HELP gatepost_gate_list_confirmed_age_seconds Seconds since gate list confirmation.
# TYPE gatepost_gate_list_confirmed_age_seconds gauge
gatepost_gate_list_confirmed_age_seconds{gate="gate1"} 6
gatepost_gate_list_confirmed_age_seconds{gate="gate2"} 5
gatepost_gate_list_confirmed_age_seconds{gate="north1"} 7
gatepost_gate_list_confirmed_age_seconds{gate="north2"} 6
# HELP gatepost_ticket_list_info Active hub list SHA-256.
# TYPE gatepost_ticket_list_info gauge
gatepost_ticket_list_info{version="be411e8930b616d851c85fd2cb14ee2c81e795e2221535d4a1760a66ae160ca4"} 1
# HELP gatepost_ticket_list_age_seconds Seconds since list modification.
# TYPE gatepost_ticket_list_age_seconds gauge
gatepost_ticket_list_age_seconds 38
# HELP gatepost_dc_sync_attempts_total Data-centre sync outcomes.
# TYPE gatepost_dc_sync_attempts_total counter
gatepost_dc_sync_attempts_total{outcome="success"} 1
gatepost_dc_sync_attempts_total{outcome="error"} 0
# HELP gatepost_worker_queue_depth Queued gate connections.
# TYPE gatepost_worker_queue_depth gauge
gatepost_worker_queue_depth 0
# HELP gatepost_http_requests_total HTTP requests by route and status.
# TYPE gatepost_http_requests_total counter
gatepost_http_requests_total{route="tickets",status="200"} 4
gatepost_http_requests_total{route="tickets",status="206"} 0
gatepost_http_requests_total{route="tickets",status="304"} 0
gatepost_http_requests_total{route="tickets",status="400"} 0
gatepost_http_requests_total{route="tickets",status="403"} 0
gatepost_http_requests_total{route="tickets",status="404"} 0
gatepost_http_requests_total{route="tickets",status="405"} 0
gatepost_http_requests_total{route="tickets",status="416"} 0
gatepost_http_requests_total{route="tickets",status="503"} 0
gatepost_http_requests_total{route="tickets",status="500"} 0
gatepost_http_requests_total{route="tickets",status="incomplete"} 0
gatepost_http_requests_total{route="health",status="200"} 0
gatepost_http_requests_total{route="health",status="206"} 0
gatepost_http_requests_total{route="health",status="304"} 0
gatepost_http_requests_total{route="health",status="400"} 0
gatepost_http_requests_total{route="health",status="403"} 0
gatepost_http_requests_total{route="health",status="404"} 0
gatepost_http_requests_total{route="health",status="405"} 0
gatepost_http_requests_total{route="health",status="416"} 0
gatepost_http_requests_total{route="health",status="503"} 0
gatepost_http_requests_total{route="health",status="500"} 0
gatepost_http_requests_total{route="other",status="200"} 0
gatepost_http_requests_total{route="other",status="206"} 0
gatepost_http_requests_total{route="other",status="304"} 0
gatepost_http_requests_total{route="other",status="400"} 0
gatepost_http_requests_total{route="other",status="403"} 0
gatepost_http_requests_total{route="other",status="404"} 0
gatepost_http_requests_total{route="other",status="405"} 0
gatepost_http_requests_total{route="other",status="416"} 0
gatepost_http_requests_total{route="other",status="503"} 0
gatepost_http_requests_total{route="other",status="500"} 0
# HELP gatepost_tls_handshake_failures_total Failed hub TLS handshakes.
# TYPE gatepost_tls_handshake_failures_total counter
gatepost_tls_handshake_failures_total{listener="gate",reason="certificate_expired"} 0
gatepost_tls_handshake_failures_total{listener="gate",reason="certificate_not_yet_valid"} 0
gatepost_tls_handshake_failures_total{listener="gate",reason="certificate_untrusted"} 0
gatepost_tls_handshake_failures_total{listener="gate",reason="certificate_invalid"} 0
gatepost_tls_handshake_failures_total{listener="gate",reason="no_certificate"} 0
gatepost_tls_handshake_failures_total{listener="gate",reason="rejected_by_peer"} 0
gatepost_tls_handshake_failures_total{listener="gate",reason="protocol"} 0
gatepost_tls_handshake_failures_total{listener="gate",reason="timeout"} 0
gatepost_tls_handshake_failures_total{listener="status",reason="certificate_expired"} 0
gatepost_tls_handshake_failures_total{listener="status",reason="certificate_not_yet_valid"} 0
gatepost_tls_handshake_failures_total{listener="status",reason="certificate_untrusted"} 0
gatepost_tls_handshake_failures_total{listener="status",reason="certificate_invalid"} 0
gatepost_tls_handshake_failures_total{listener="status",reason="no_certificate"} 0
gatepost_tls_handshake_failures_total{listener="status",reason="rejected_by_peer"} 0
gatepost_tls_handshake_failures_total{listener="status",reason="protocol"} 0
gatepost_tls_handshake_failures_total{listener="status",reason="timeout"} 0
```
