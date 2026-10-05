#!/bin/sh
# Watch whether the primary next hop answers and select the hub's data-centre route.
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
while :; do
  stage=clock_failed
  started_ms=$(date +%s%3N)
  if ping -c 1 -W 1 10.77.20.2 >/dev/null 2>&1; then
    if [ "$state" = 4g ]; then
      stage=restore_route_failed
      ip route add 10.77.30.0/24 via 10.77.20.2 metric 100
      state=fibre
      printf 'time=%s level=INFO event=uplink state=fibre\n' "$(date +%s%6N)" >&2
    fi
  elif [ "$state" = fibre ]; then
    stage=remove_route_failed
    ip route del 10.77.30.0/24 via 10.77.20.2 metric 100
    state=4g
    printf 'time=%s level=WARN event=uplink state=4g reason=next_hop_unreachable\n' \
      "$(date +%s%6N)" >&2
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
