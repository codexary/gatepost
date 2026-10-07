#!/bin/sh
# Check the data centre through the fibre with marked pings, even while traffic uses 4G.
set -eu
stage=startup
state=fibre

cleanup() {
  status=$?
  trap - 0
  if [ "$status" -ne 0 ]; then
    printf 'time=%s level=ERROR event=uplink state=error reason=%s\n' \
      "$(date +%s%6N)" "$stage" >&2
  fi
  exit "$status"
}
trap cleanup 0
trap 'exit 1' HUP INT TERM

for command in ip ping date awk sleep; do
  command -v "$command" >/dev/null
done
stage=policy_route_failed
ip route replace 10.77.30.0/24 via 10.77.20.2 table 130
stage=policy_rule_failed
rules=$(ip -4 rule show)
if ! printf '%s\n' "$rules" | awk '
  $1 == "130:" && $2 == "from" && $3 == "all" && $4 == "fwmark" &&
    $5 == "0x30" && $6 == "lookup" && $7 == "130" { found = 1 }
  END { exit !found }'; then
  ip rule add fwmark 0x30 table 130 priority 130
fi
while :; do
  stage=clock_failed
  started_ms=$(date +%s%3N)
  # ping takes the mark in decimal: 48 is the 0x30 that the policy rule matches.
  if ping -m 48 -c 1 -W 1 10.77.30.10 >/dev/null 2>&1; then
    if [ "$state" = 4g ]; then
      stage=restore_route_failed
      ip route add 10.77.30.0/24 via 10.77.20.2 metric 100
      state=fibre
      printf 'time=%s level=INFO event=uplink state=fibre\n' "$(date +%s%6N)" >&2
    fi
  else
    probe_status=$?
    if [ "$probe_status" -ne 1 ]; then
      stage="probe_failed status=$probe_status"
      exit "$probe_status"
    fi
    if [ "$state" = fibre ]; then
      stage=remove_route_failed
      ip route del 10.77.30.0/24 via 10.77.20.2 metric 100
      state=4g
      printf 'time=%s level=WARN event=uplink state=4g reason=dc_unreachable_via_fibre\n' \
        "$(date +%s%6N)" >&2
    fi
  fi
  stage=clock_failed
  finished_ms=$(date +%s%3N)
  remaining_ms=$((1000 - finished_ms + started_ms))
  if [ "$remaining_ms" -gt 0 ]; then
    stage=wait_failed
    delay=$(awk -v ms="$remaining_ms" 'BEGIN { printf "%.3f", ms / 1000 }')
    sleep "$delay"
  fi
done
