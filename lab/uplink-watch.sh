#!/bin/sh
# Check the data centre through the fibre with marked pings, even while traffic uses 4G.
# Switch after three consecutive failures; return after five consecutive successes by default.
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

for command in ip date awk sleep; do
  command -v "$command" >/dev/null
done

validate_integer() {
  number=$1
  case "$number" in ''|*[!0-9]*) exit 1 ;; esac
  # Strip leading zeroes so shell arithmetic always reads decimal.
  while :; do
    case "$number" in 0?*) number=${number#0} ;; *) break ;; esac
  done
  [ "$number" -ge "$2" ] 2>/dev/null || exit 1
}

# The override names an executable; it receives the same arguments as ping.
stage=invalid_probe
probe=${GATEPOST_UPLINK_PROBE-ping}
[ -n "$probe" ]
command -v "$probe" >/dev/null
stage=invalid_interval_ms
validate_integer "${GATEPOST_UPLINK_INTERVAL_MS-1000}" 0
interval_ms=$number
max_probes=
if [ "${GATEPOST_UPLINK_MAX_PROBES+x}" = x ]; then
  stage=invalid_max_probes
  validate_integer "$GATEPOST_UPLINK_MAX_PROBES" 1
  max_probes=$number
fi
probes=0
stage=invalid_failures
validate_integer "${GATEPOST_UPLINK_FAILURES-3}" 1
failures_to_switch=$number
stage=invalid_successes
validate_integer "${GATEPOST_UPLINK_SUCCESSES-5}" 1
successes_to_return=$number
failures=0
successes=0

uplink_decide() {
  action=none
  case "$1" in
    0)
      failures=0
      if [ "$state" = 4g ]; then
        successes=$((successes + 1))
        if [ "$successes" -ge "$successes_to_return" ]; then action=fibre; fi
      else
        successes=0
      fi
      ;;
    1)
      successes=0
      if [ "$state" = fibre ]; then
        failures=$((failures + 1))
        if [ "$failures" -ge "$failures_to_switch" ]; then action=4g; fi
      else
        failures=0
      fi
      ;;
    *) stage="probe_failed status=$1"; exit "$1" ;;
  esac
}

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
thresholds="failures_to_switch=$failures_to_switch successes_to_return=$successes_to_return"
printf 'time=%s level=INFO event=uplink state=fibre %s interval_ms=%s\n' \
  "$(date +%s%6N)" "$thresholds" "$interval_ms" >&2
heartbeat() {
  [ "${GATEPOST_UPLINK_HEARTBEAT+x}" = x ] || return 0
  stage=heartbeat_failed
  # A shell has no portable monotonic clock; the hub shares this wall clock.
  : > "$GATEPOST_UPLINK_HEARTBEAT"
}
heartbeat
while :; do
  heartbeat
  if [ "$interval_ms" -gt 0 ]; then
    stage=clock_failed
    started_ms=$(date +%s%3N)
  fi
  # ping takes the mark in decimal: 48 is the 0x30 that the policy rule matches.
  probe_status=0
  "$probe" -m 48 -c 1 -W 1 10.77.30.10 >/dev/null 2>&1 || probe_status=$?
  uplink_decide "$probe_status"
  case "$action" in
    fibre)
      stage=restore_route_failed
      ip route add 10.77.30.0/24 via 10.77.20.2 metric 100
      state=fibre
      printf 'time=%s level=INFO event=uplink state=fibre successes=%s\n' \
        "$(date +%s%6N)" "$successes" >&2
      ;;
    4g)
      stage=remove_route_failed
      ip route del 10.77.30.0/24 via 10.77.20.2 metric 100
      state=4g
      printf 'time=%s level=WARN event=uplink state=4g %s failures=%s\n' \
        "$(date +%s%6N)" 'reason=dc_unreachable_via_fibre' "$failures" >&2
      ;;
  esac
  if [ -n "$max_probes" ]; then
    probes=$((probes + 1))
    if [ "$probes" -ge "$max_probes" ]; then exit 0; fi
  fi
  if [ "$interval_ms" -gt 0 ]; then
    stage=clock_failed
    finished_ms=$(date +%s%3N)
    remaining_ms=$((interval_ms - (finished_ms - started_ms)))
    if [ "$remaining_ms" -gt 0 ]; then
      stage=wait_failed
      delay=$(awk -v ms="$remaining_ms" 'BEGIN { printf "%.3f", ms / 1000 }')
      sleep "$delay"
    fi
  fi
done
