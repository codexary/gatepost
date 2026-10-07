#!/bin/sh
set -eu
export LC_ALL=C
cd "$(dirname "$0")/.."
compose='docker compose -f lab/compose.yaml'
stage=readiness
failed=0
completed=0
rule=0
tag=uplink-flap-$$

run() {
  service=$1
  shift
  $compose exec -T "$service" env LC_ALL=C "$@"
}

remove_loss() {
  if [ "$rule" -eq 0 ]; then return 0; fi
  if run router sh -s -- "$tag" <<'SH'
set -eu
set -- FORWARD -s 10.77.20.10 -d 10.77.30.10 -p icmp --icmp-type echo-request \
  -m statistic --mode nth --every 4 --packet 0 -m comment --comment "$1" -j DROP
status=0
iptables -w -C "$@" 2>/dev/null || status=$?
case "$status" in
  0) iptables -w -D "$@" ;;
  1) iptables -w -S FORWARD >/dev/null ;;
  *) exit "$status" ;;
esac
SH
  then
    rule=0
  else
    printf 'cleanup loss rule: FAIL\n' >&2
    return 1
  fi
}

cleanup() {
  status=$?
  trap - 0
  trap '' HUP INT TERM
  if ! remove_loss; then status=1; fi
  if [ "$completed" -eq 0 ]; then
    printf '%s: FAIL (setup or command failed)\n' "$stage" >&2
    status=1
  fi
  exit "$status"
}
trap cleanup 0
trap 'exit 1' HUP INT TERM

now_ms() {
  stamp=$(run hub date +%s.%N)
  printf '%s\n' "$stamp" | awk '{ printf "%.0f\n", $1 * 1000 }'
}

read_logs() {
  logs=$($compose logs --no-color --no-log-prefix hub)
}

has_state() {
  printf '%s\n' "$logs" | awk -v event="event=$1" -v state="state=$2" '
    $3 == event { latest = $4 }
    END { exit latest != state }'
}

fibre_route() {
  route=$(run hub ip route get 10.77.30.10)
  case " $route " in *' via 10.77.20.2 '*) return 0 ;; *) return 1 ;; esac
}

report() {
  if [ "$2" -eq 1 ]; then
    printf '%s: ok\n' "$1"
  else
    printf '%s: FAIL\n' "$1"
    failed=$((failed + 1))
  fi
}

printf 'kernel='
run hub uname -srm
ready_start=$(now_ms)
while :; do
  read_logs
  if fibre_route && has_state dc_link connected && has_state dc_sync available; then
    elapsed=$(($(now_ms) - ready_start))
    [ "$elapsed" -le 90000 ] || exit 1
    printf 'readiness: ok\n'
    break
  fi
  elapsed=$(($(now_ms) - ready_start))
  [ "$elapsed" -lt 90000 ] || exit 1
  sleep 1
done

stage='lose one ICMP request in four'
# Include changes during insertion, and keep the rule installed for a full 60 seconds.
window_start=$(now_ms)
rule=1
run router iptables -w -I FORWARD 1 -s 10.77.20.10 -d 10.77.30.10 \
  -p icmp --icmp-type echo-request -m statistic --mode nth --every 4 --packet 0 \
  -m comment --comment "$tag" -j DROP
hold_start=$(now_ms)
while :; do
  read_logs
  window_end=$(now_ms)
  [ "$((window_end - hold_start))" -lt 60000 ] || break
  sleep 1
done
remove_loss
read_logs
changes=$(printf '%s\n' "$logs" | awk -v start="$window_start" -v end="$window_end" '
  BEGIN { state = "state=fibre" }
  $1 ~ /^time=[0-9]+$/ && $3 == "event=uplink" &&
      ($4 == "state=4g" || $4 == "state=fibre") {
    split($1, stamp, "=")
    if (stamp[2] / 1000 >= start && stamp[2] / 1000 <= end && $4 != state) {
      print
      state = $4
    }
  }')
count=$(printf '%s\n' "$changes" | awk 'NF { n++ } END { print n+0 }')
printf 'event=uplink state changes: %s\n' "$count"
if [ -n "$changes" ]; then printf '%s\n' "$changes"; fi
stage='1: no switch while one probe in four is lost'
no_switch=0
if [ "$count" -eq 0 ]; then no_switch=1; fi
report "$stage" "$no_switch"
stage='2: the hub ends on the fibre route'
fibre_ok=0
if fibre_route; then fibre_ok=1; fi
printf 'hub route: %s\n' "$route"
report "$stage" "$fibre_ok"
printf 'result: %s checks failed\n' "$failed"
completed=1
if [ "$failed" -ne 0 ]; then exit 1; fi
