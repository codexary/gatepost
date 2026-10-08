#!/bin/sh
set -eu
export LC_ALL=C
cd "$(dirname "$0")/.."
compose='docker compose -f lab/compose.yaml'
stage=readiness
failed=0
completed=0
fibre_if=
rules=
work=
jobs=
tag=uplink-reset-$$

run() {
  service=$1
  shift
  $compose exec -T "$service" env LC_ALL=C "$@"
}

remove_rule() {
  run router sh -s -- "$1" "$fibre_if" "$tag" <<'SH'
set -eu
kind=$1
dev=$2
tag=$3
case "$kind" in
  forward_in) set -- FORWARD -i "$dev" ;;
  forward_out) set -- FORWARD -o "$dev" ;;
  output) set -- OUTPUT -o "$dev" ;;
  input) set -- INPUT -i "$dev" ;;
  *) exit 1 ;;
esac
# A signal may arrive before insertion; an absent tagged rule needs no deletion.
status=0
iptables -w -C "$@" -m comment --comment "$tag" -j DROP 2>/dev/null || status=$?
case "$status" in
  0) iptables -w -D "$@" -m comment --comment "$tag" -j DROP ;;
  1) iptables -w -S "$1" >/dev/null ;;
  *) exit "$status" ;;
esac
SH
}

remove_cut() {
  remaining=
  cleanup_failed=0
  for entry in $rules; do
    if remove_rule "$entry"; then
      :
    else
      printf 'cleanup %s: FAIL\n' "$entry" >&2
      remaining="$remaining $entry"
      cleanup_failed=1
    fi
  done
  rules=$remaining
  return "$cleanup_failed"
}

# Use the same clock as the hub's log timestamps, in milliseconds for arithmetic.
now_ms() {
  stamp=$(run hub date +%s.%N) || return 1
  printf '%s\n' "$stamp" | awk '{ printf "%.0f\n", $1 * 1000 }'
}

seconds() {
  awk -v ms="$1" 'BEGIN { printf "%.1f", ms / 1000 }'
}

read_logs() {
  logs=$($compose logs --no-color --no-log-prefix hub)
}

has_state() {
  printf '%s\n' "$logs" | awk -v event="event=$1" -v state="state=$2" '
    $3 == event { latest = $4 }
    END { exit latest != state }'
}

first_event() {
  printf '%s\n' "$logs" | awk -v start="$1" -v end="${4:-0}" \
    -v event="event=$2" -v state="state=$3" '
    $1 ~ /^time=[0-9]+$/ && $3 == event && $4 == state {
      split($1, stamp, "=")
      time_ms = stamp[2] / 1000
      if (time_ms >= start && (!end || time_ms <= end)) { print; exit }
    }'
}

print_event() {
  printf '%s\n' "$2" | awk -v start="$1" -v phase="$3" '
    {
      split($1, stamp, "=")
      printf "%s after %.1f s: %s\n", phase, (stamp[2] / 1000 - start) / 1000, $0
    }'
}

report() {
  if [ "$2" -eq 1 ]; then
    printf '%s: ok\n' "$1"
  else
    printf '%s: FAIL\n' "$1"
    failed=$((failed + 1))
  fi
}

# The supervisor records the child's exit status even when cleanup stops it.
# All files live on the hub; no data-centre log text is written to stdout.
start_job() {
  job=$1
  shift
  jobs="$jobs $job"
  run hub sh -s -- "$work" "$job" "$@" <<'SH'
set -eu
dir=$1
name=$2
shift 2
: > "$dir/$name.out"
: > "$dir/$name.err"
(
  "$@" &
  child=$!
  printf '%s\n' "$child" > "$dir/$name.pid"
  status=0
  wait "$child" || status=$?
  printf '%s\n' "$status" > "$dir/$name.status"
) </dev/null >"$dir/$name.out" 2>"$dir/$name.err" &
SH
}

job_done() {
  # Missing means still running; any other read/exec error is a setup failure.
  job_status=$(run hub sh -c '
    if [ -f "$1/$2.status" ]; then cat "$1/$2.status"; fi
  ' sh "$work" "$1") || return 1
}

wait_job() {
  waiting=$1
  wait_start=$(now_ms) || return 1
  while :; do
    job_done "$waiting" || return 1
    wait_now=$(now_ms) || return 1
    elapsed=$((wait_now - wait_start))
    if [ -n "$job_status" ]; then
      [ "$elapsed" -le 8000 ]
      return
    fi
    [ "$elapsed" -lt 8000 ] || return 1
    sleep 0.1
  done
}

stop_job() {
  stopping=$1
  stop_signal=$2
  # Wait for registration too, in case a signal interrupted start_job.
  stop_start=$(now_ms) || return 1
  while :; do
    registered=$(run hub sh -c '
      if [ -s "$1/$2.pid" ]; then printf yes; fi
    ' sh "$work" "$stopping") || return 1
    [ "$registered" != yes ] || break
    stop_now=$(now_ms) || return 1
    [ "$((stop_now - stop_start))" -lt 5000 ] || return 1
    sleep 0.1
  done
  run hub sh -s -- "$work" "$stopping" "$stop_signal" <<'SH' || return 1
set -eu
dir=$1
name=$2
if [ ! -f "$dir/$name.status" ]; then
  pid=$(cat "$dir/$name.pid")
  if ! kill -s "$3" "$pid"; then
    # The process may have finished between the status check and kill.
    [ -f "$dir/$name.status" ] || exit 1
  fi
fi
SH
  wait_job "$stopping"
}

cleanup() {
  status=$?
  trap - 0
  trap '' HUP INT TERM
  if ! remove_cut; then
    failed=$((failed + 1))
    status=1
  fi
  for entry in $jobs; do
    case "$entry" in capture*) signal=INT ;; *) signal=TERM ;; esac
    if stop_job "$entry" "$signal"; then
      case "$entry:$job_status" in
        *:0|client*:143) : ;;
        *) printf 'cleanup %s: FAIL (status %s)\n' "$entry" "$job_status" >&2
           failed=$((failed + 1)); status=1 ;;
      esac
    else
      printf 'cleanup %s: FAIL (could not stop job)\n' "$entry" >&2
      failed=$((failed + 1))
      status=1
    fi
  done
  if [ -n "$work" ]; then
    if ! run hub rm -rf -- "$work"; then
      printf 'cleanup temporary files: FAIL\n' >&2
      failed=$((failed + 1))
      status=1
    fi
  fi
  if [ "$completed" -eq 0 ]; then
    printf '%s: FAIL (setup or command failed)\n' "$stage" >&2
    failed=$((failed + 1))
    status=1
  fi
  printf 'result: %s checks failed\n' "$failed"
  if [ "$failed" -ne 0 ]; then status=1; fi
  exit "$status"
}
trap cleanup 0
trap 'exit 1' HUP INT TERM

count_requests() {
  dc_logs=$($compose logs --no-color --no-log-prefix dc)
  printf '%s\n' "$dc_logs" | awk -v address="$1" '
    $1 == address && $2 == "-" && $3 == "-" &&
      /\] ".*" [0-9][0-9][0-9] / { count++ }
    END { print count + 0 }'
}

route_via() {
  route=$(run hub ip route get 10.77.30.10) || exit 1
  case " $route " in *" via $1 "*) return 0 ;; *) return 1 ;; esac
}

wait_switch() {
  target=$1
  gateway=$2
  moment=$3
  limit=$4
  label=$5
  while :; do
    read_logs
    event=$(first_event "$moment" uplink "$target" "$((moment + limit))")
    route_ok=0
    if route_via "$gateway"; then route_ok=1; fi
    elapsed=$(($(now_ms) - moment))
    if [ "$elapsed" -le "$limit" ] && [ -n "$event" ] && [ "$route_ok" -eq 1 ]; then
      print_event "$moment" "$event" "$label"
      printf 'hub route: %s\n' "$route"
      return 0
    fi
    [ "$elapsed" -lt "$limit" ] || return 1
    sleep 0.2
  done
}

open_old() {
  phase=$1
  stage="$2"
  client="client$phase"
  start_job "$client" python3 /src/lab/uplink-reset-client.py keep \
    --signal "$work/send$phase"
  open_start=$(now_ms)
  first_ok=0
  while :; do
    client_output=$(run hub cat "$work/$client.out")
    port=$(printf '%s\n' "$client_output" | awk '
      $1 == "port" && $2 ~ /^[0-9]+$/ && $2 > 0 && $2 < 65536 && NF == 2 { print $2 }')
    elapsed=$(($(now_ms) - open_start))
    if [ -n "$port" ]; then
      if [ "$elapsed" -le 10000 ] && printf '%s\n' "$client_output" |
          grep -Eq '^first reply HTTP/1[.]1 304 '; then first_ok=1; fi
      break
    fi
    job_done "$client"
    [ -z "$job_status" ] || break
    [ "$elapsed" -lt 10000 ] || break
    sleep 0.1
  done
  printf '%s\n' "$client_output"
  report "$stage" "$first_ok"
  # No usable old connection means the rest of this phase cannot supply evidence.
  [ "$first_ok" -eq 1 ] || exit 1
  capture="capture$phase"
  filter="tcp and src host 10.77.30.10 and src port 8080"
  filter="$filter and dst host 10.77.20.10 and dst port $port"
  filter="$filter and (tcp[tcpflags] & tcp-rst != 0)"
  start_job "$capture" tcpdump -i any -nn -U -Z root -c 1 -s 128 \
    -w "$work/$capture.pcap" "$filter"
  capture_start=$(now_ms)
  while :; do
    capture_err=$(run hub cat "$work/$capture.err")
    if printf '%s\n' "$capture_err" | grep -q 'listening on '; then break; fi
    job_done "$capture"
    if [ -n "$job_status" ]; then
      printf 'tcpdump startup: FAIL (status %s)\n' "$job_status"
      exit 1
    fi
    [ "$(($(now_ms) - capture_start))" -lt 5000 ] || exit 1
    sleep 0.1
  done
  printf 'capture ready for hub port %s: ok\n' "$port"
}

check_reset() {
  stage=$1
  resend_start=$(now_ms)
  run hub touch "$work/send$phase"
  reset_ok=0
  if wait_job "$client"; then
    client_output=$(run hub cat "$work/$client.out")
    outcome=$(printf '%s\n' "$client_output" | awk 'NR > 2')
    printf '%s\n' "$outcome"
    if [ "$job_status" -eq 0 ] && [ "$outcome" = reset ]; then reset_ok=1; fi
  else
    printf 'client completion deadline: FAIL\n'
  fi
  # Let capture finish on the matching segment, including any packet-buffer delay.
  if ! wait_job "$capture"; then
    printf 'capture completion deadline: FAIL\n'
    reset_ok=0
  fi
  stop_job "$capture" INT
  if [ "$job_status" -ne 0 ]; then
    printf 'tcpdump capture: FAIL (status %s)\n' "$job_status"
    report "$stage" 0
    return
  fi
  # ECONNRESET alone could come from the hub's own stack. The capture must show
  # a reset from the data centre to this exact connection after its second send.
  display="ip.src == 10.77.30.10 && tcp.srcport == 8080 && ip.dst == 10.77.20.10"
  display="$display && tcp.dstport == $port && tcp.flags.reset == 1"
  # Keep tshark diagnostics, including its root banner, in the raw work log only.
  read_status=0
  packets=$(run hub sh -c 'log=$1; shift; exec "$@" 2>"$log"' sh \
    "$work/$capture.tshark.err" tshark -n -r "$work/$capture.pcap" -Y "$display" \
    -T fields -e frame.time_epoch -e ip.src -e tcp.srcport -e ip.dst -e tcp.dstport) \
    || read_status=$?
  if [ "$read_status" -ne 0 ]; then
    printf 'tshark capture read: FAIL (status %s)\n' "$read_status"
    report "$stage" 0
    return
  fi
  evidence=$(printf '%s\n' "$packets" | awk -v start="$resend_start" '
    NF == 5 && $1 * 1000 >= start {
      printf "RST after %.1f s since second send: %s:%s -> %s:%s\n",
        ($1 * 1000 - start) / 1000, $2, $3, $4, $5
    }')
  rst_count=$(printf '%s\n' "$evidence" | awk 'NF { n++ } END { print n+0 }')
  if [ -n "$evidence" ]; then printf '%s\n' "$evidence"; fi
  printf 'captured RST count: %s\n' "$rst_count"
  if [ "$rst_count" -lt 1 ]; then reset_ok=0; fi
  report "$stage" "$reset_ok"
}

check_fresh() {
  stage=$1
  address=$2
  baseline=$3
  fresh_status=0
  fresh=$(run hub python3 /src/lab/uplink-reset-client.py fresh) || fresh_status=$?
  printf '%s\n' "$fresh"
  fresh_ok=0
  if [ "$fresh_status" -eq 0 ] && printf '%s\n' "$fresh" |
      grep -Eq '^HTTP/1[.]1 304 '; then fresh_ok=1; fi
  count_start=$(now_ms)
  while :; do
    current=$(count_requests "$address")
    gained=$((current - baseline))
    elapsed=$(($(now_ms) - count_start))
    if [ "$gained" -ge 1 ] && [ "$elapsed" -le 5000 ]; then break; fi
    if [ "$elapsed" -ge 5000 ]; then fresh_ok=0; break; fi
    sleep 0.1
  done
  printf 'data-centre requests from %s: start=%s end=%s since_switch_step=%s\n' \
    "$address" "$baseline" "$current" "$gained"
  report "$stage" "$fresh_ok"
}

printf 'kernel='
run hub uname -srm
ready_start=$(now_ms)
while :; do
  read_logs
  elapsed=$(($(now_ms) - ready_start))
  if [ "$elapsed" -le 90000 ] && has_state dc_link connected &&
      has_state dc_sync available && route_via 10.77.20.2; then
    printf 'readiness: ok\nhub route: %s\n' "$route"
    break
  fi
  [ "$elapsed" -lt 90000 ] || exit 1
  sleep 1
done
work=$(run hub mktemp -d /tmp/uplink-reset.XXXXXX)
addresses=$(run router ip -o -4 addr show)
fibre_if=$(printf '%s\n' "$addresses" | awk '
  $4 == "10.77.30.2/24" { sub(/@.*/, "", $2); dev = $2; count++ }
  END { if (count != 1) exit 1; print dev }')

printf 'phase 1: fibre -> 4G\n'
open_old 1 '1: the first request through the fibre answers 304'
stage='cut beyond the primary router'
rules='input output forward_out forward_in'
rules_start=$(now_ms)
run router sh -s -- "$fibre_if" "$tag" <<'SH'
set -eu
dev=$1
tag=$2
iptables -w -I FORWARD -i "$dev" -m comment --comment "$tag" -j DROP
iptables -w -I FORWARD -o "$dev" -m comment --comment "$tag" -j DROP
iptables -w -I OUTPUT -o "$dev" -m comment --comment "$tag" -j DROP
iptables -w -I INPUT -i "$dev" -m comment --comment "$tag" -j DROP
SH
# An outage starts only once all rules are in; recovery can start as soon as
# the first rule is gone, so time the cut after insertion and recovery before removal.
cut_start=$(now_ms)
backup_start=$(count_requests 10.77.30.3)
printf 'rules installed in %s s\n' "$(seconds "$((cut_start - rules_start))")"
wait_switch 4g 10.77.20.3 "$cut_start" 20000 'switched to 4G since cut'
check_reset '2: the old connection is reset'
check_fresh '3: a new connection works through 4G' 10.77.30.3 "$backup_start"

printf 'phase 2: 4G -> fibre\n'
stage='confirm the backup route'
route_via 10.77.20.3
open_old 2 '4: the first request through 4G answers 304'
stage='remove the cut and wait for fibre'
recovery_start=$(now_ms)
run router sh -s -- "$fibre_if" "$tag" <<'SH'
set -eu
dev=$1
tag=$2
iptables -w -D INPUT -i "$dev" -m comment --comment "$tag" -j DROP
iptables -w -D OUTPUT -o "$dev" -m comment --comment "$tag" -j DROP
iptables -w -D FORWARD -o "$dev" -m comment --comment "$tag" -j DROP
iptables -w -D FORWARD -i "$dev" -m comment --comment "$tag" -j DROP
SH
rules=
recovery_end=$(now_ms)
printf 'rules removed in %s s\n' "$(seconds "$((recovery_end - recovery_start))")"
fibre_start=$(count_requests 10.77.30.2)
wait_switch fibre 10.77.20.2 "$recovery_start" 30000 'switched to fibre since removal'
check_reset '5: the connection opened through 4G is reset after the return'
check_fresh '6: a new connection works through the fibre' 10.77.30.2 "$fibre_start"
completed=1
