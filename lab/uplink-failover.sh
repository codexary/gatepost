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
staff_route=0
tag=uplink-failover-$$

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

remove_staff_route() {
  if [ "$staff_route" -eq 0 ]; then return 0; fi
  if run staff-laptop sh -s <<'SH'
set -eu
route=$(ip -4 route show exact 10.77.30.0/24)
if [ -n "$route" ]; then
  ip route del 10.77.30.0/24 via 10.77.20.2
fi
SH
  then
    staff_route=0
  else
    printf 'cleanup staff route: FAIL\n' >&2
    return 1
  fi
}

staff_http() {
  # The routers translate only the hub, so this request retains the staff address.
  staff_routes=$(run staff-laptop ip -4 route show exact 10.77.30.0/24)
  [ -z "$staff_routes" ]
  # Register before adding the route so a signal during the call still triggers cleanup.
  staff_route=1
  run staff-laptop ip route add 10.77.30.0/24 via 10.77.20.2
  staff_status=0
  run staff-laptop curl -sS -m 3 http://10.77.30.10:8080/health || staff_status=$?
  remove_staff_route
}

cleanup() {
  status=$?
  trap - 0
  trap '' HUP INT TERM
  if ! remove_cut; then status=1; fi
  if ! remove_staff_route; then status=1; fi
  if [ "$completed" -eq 0 ]; then
    printf '%s: FAIL (setup or command failed)\n' "$stage" >&2
    status=1
  fi
  exit "$status"
}
trap cleanup 0
trap 'exit 1' HUP INT TERM

# Use the same clock as the hub's log timestamps, in milliseconds for arithmetic.
now_ms() {
  stamp=$(run hub date +%s.%N)
  printf '%s\n' "$stamp" | awk '{ printf "%.0f\n", $1 * 1000 }'
}

seconds() {
  awk -v ms="$1" 'BEGIN { printf "%.1f", ms / 1000 }'
}

read_logs() {
  logs=$($compose logs --no-color --no-log-prefix hub)
}

count_backup_requests() {
  dc_logs=$($compose logs --no-color --no-log-prefix dc)
  printf '%s\n' "$dc_logs" | awk '
    $1 == "10.77.30.3" && $2 == "-" && $3 == "-" &&
      /\] ".*" [0-9][0-9][0-9] / { count++ }
    END { print count + 0 }'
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

observe_cut() {
  if [ -z "$link_failed" ]; then
    link_failed=$(first_event "$cut_start" dc_link failed)
    if [ -n "$link_failed" ]; then print_event "$cut_start" "$link_failed" 'while cut'; fi
  fi
  if [ -z "$sync_failed" ]; then
    sync_failed=$(first_event "$cut_start" dc_sync failed)
    if [ -n "$sync_failed" ]; then print_event "$cut_start" "$sync_failed" 'while cut'; fi
  fi
  if [ -z "$link_connected" ]; then
    link_connected=$(first_event "$cut_start" dc_link connected)
    if [ -n "$link_connected" ]; then
      print_event "$cut_start" "$link_connected" 'while cut'
    fi
  fi
}

printf 'kernel='
run hub uname -srm
ready_start=$(now_ms)
while :; do
  read_logs
  elapsed=$(($(now_ms) - ready_start))
  if [ "$elapsed" -le 90000 ] && has_state dc_link connected && has_state dc_sync available; then
    printf 'readiness: ok\n'
    break
  fi
  [ "$elapsed" -lt 90000 ] || exit 1
  sleep 1
done

stage='1: the data centre has seen only the two exits'
dc_logs=$($compose logs --no-color --no-log-prefix dc)
addresses=$(printf '%s\n' "$dc_logs" | awk '
  $2 == "-" && $3 == "-" && /\] ".*" [0-9][0-9][0-9] / { counts[$1]++ }
  END { for (address in counts) print address, counts[address] }' | sort)
printf 'data-centre request addresses (address count):\n%s\n' "${addresses:-none}"
exits_ok=0
if printf '%s\n' "$addresses" | awk '
  NF { seen++; if ($1 != "10.77.30.2" && $1 != "10.77.30.3") bad = 1 }
  END { exit !seen || bad }'; then exits_ok=1; fi
staff_http
if [ "$staff_status" -eq 7 ]; then
  printf 'staff-laptop HTTP refused (curl status 7): ok\n'
else
  printf 'staff-laptop HTTP refused: FAIL (curl status %s, expected 7)\n' "$staff_status"
  exits_ok=0
fi
report "$stage" "$exits_ok"

stage='cut beyond the primary router'
addresses=$(run router ip -o -4 addr show)
fibre_if=$(printf '%s\n' "$addresses" | awk '
  $4 == "10.77.30.2/24" { sub(/@.*/, "", $2); dev = $2; count++ }
  END { if (count != 1) exit 1; print dev }')
printf 'cut interface: %s\n' "$fibre_if"
# Register before insertion so cleanup also handles a partially installed cut.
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
backup_requests_start=$(count_backup_requests)
printf 'rules installed in %s s\n' "$(seconds "$((cut_start - rules_start))")"
link_failed=
sync_failed=
link_connected=

stage='2: the cut looks like the incident; interface UP and connected route present'
link=$(run router ip link show dev "$fibre_if")
route=$(run router ip -4 route show 10.77.30.0/24)
printf '%s\n%s\n' "$link" "$route"
link_ok=0
if printf '%s\n' "$link" | grep -Eq ' state UP([[:space:]]|$)' &&
    printf '%s\n' "$route" | awk -v dev="$fibre_if" '
      $1 == "10.77.30.0/24" && $2 == "dev" && $3 == dev { found = 1 }
      END { exit !found }'; then link_ok=1; fi
report "$stage" "$link_ok"

stage='3: the cut looks like the incident; primary next hop answers'
ping_ok=0
if run hub ping -c 1 -W 1 10.77.20.2; then ping_ok=1; fi
report "$stage" "$ping_ok"

stage='4: the fibre path to the data centre is broken'
staff_http
case "$staff_status" in
  28) report "$stage" 1 ;;
  *) printf 'curl exited with status %s\n' "$staff_status"; report "$stage" 0 ;;
esac

stage='5: the hub moves to the backup'
backup_route_ok=0
backup_event=
backup_reported=0
while :; do
  read_logs
  observe_cut
  now=$(now_ms)
  elapsed=$((now - cut_start))
  if [ "$backup_reported" -eq 0 ]; then
    backup_event=$(first_event "$cut_start" uplink 4g "$((cut_start + 20000))")
    if [ "$elapsed" -lt 20000 ]; then
      route=$(run hub ip route get 10.77.30.10)
      elapsed=$(($(now_ms) - cut_start))
      case " $route " in
        *' via 10.77.20.3 '*)
          if [ "$elapsed" -le 20000 ]; then backup_route_ok=1; fi
          ;;
      esac
    fi
    if [ "$backup_route_ok" -eq 1 ] && [ -n "$backup_event" ]; then
      print_event "$cut_start" "$backup_event" 'switched to 4G'
      printf 'backup route confirmed: %s\n' "$route"
      report "$stage" 1
      backup_reported=1
    elif [ "$elapsed" -ge 20000 ]; then
      if [ -n "$backup_event" ]; then
        print_event "$cut_start" "$backup_event" 'switched to 4G'
      else
        printf 'no event=uplink state=4g line within 20 s of the cut\n'
      fi
      printf 'backup route confirmed within 20 s: %s\n' "$backup_route_ok"
      report "$stage" 0
      backup_reported=1
    fi
  fi
  # Keep all four rules installed for at least 75 seconds, including on slow startup.
  [ "$elapsed" -lt 75000 ] || break
  sleep 1
done
printf 'cut held for %s s\n' "$(seconds "$elapsed")"
stage='6: the hub still reaches the data centre while the fibre is cut'
read_logs
observe_cut
connected_ok=0
backup_requests_end=$(count_backup_requests)
backup_requests=$((backup_requests_end - backup_requests_start))
printf 'data-centre requests from 10.77.30.3: start=%s end=%s during_cut=%s\n' \
  "$backup_requests_start" "$backup_requests_end" "$backup_requests"
if has_state dc_link connected && has_state dc_sync available &&
    [ "$backup_requests" -ge 1 ]; then connected_ok=1; fi
report "$stage" "$connected_ok"
if [ -z "$link_failed" ]; then printf 'while cut: event=dc_link state=failed not observed\n'; fi
if [ -z "$sync_failed" ]; then printf 'while cut: event=dc_sync state=failed not observed\n'; fi
if [ -z "$link_connected" ]; then
  printf 'while cut: event=dc_link state=connected not observed\n'
fi

stage='remove the cut'
backup_event=$(first_event "$cut_start" uplink 4g)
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
stage='7: the hub is back on the fibre'
fibre_confirmed=0
fibre_event=
recovery_ok=0
while :; do
  route=$(run hub ip route get 10.77.30.10)
  elapsed=$(($(now_ms) - recovery_start))
  fibre_ok=0
  case " $route " in
    *' via 10.77.20.2 '*)
      fibre_ok=1
      if [ "$fibre_confirmed" -eq 0 ] && [ "$elapsed" -le 60000 ]; then
        fibre_confirmed=1
        printf 'fibre route confirmed: %s\n' "$route"
      fi
      ;;
  esac
  read_logs
  fibre_event=$(first_event "$recovery_start" uplink fibre "$((recovery_start + 60000))")
  elapsed=$(($(now_ms) - recovery_start))
  if [ "$elapsed" -le 60000 ] && [ "$fibre_ok" -eq 1 ] &&
      has_state dc_link connected && has_state dc_sync available; then
    if [ -n "$fibre_event" ] || [ -z "$backup_event" ]; then
      recovery_ok=1
      break
    fi
  fi
  [ "$elapsed" -lt 60000 ] || break
  sleep 1
done
if [ "$fibre_confirmed" -eq 0 ]; then printf 'fibre route after removal: not observed\n'; fi
if [ -n "$fibre_event" ]; then
  print_event "$recovery_start" "$fibre_event" 'switched to fibre'
else
  printf 'no event=uplink line after removal\n'
fi
recovery_events=$(printf '%s\n' "$logs" | awk -v start="$recovery_start" '
  $1 ~ /^time=[0-9]+$/ && ($3 == "event=dc_link" || $3 == "event=dc_sync") {
    split($1, stamp, "=")
    if (stamp[2] / 1000 >= start) print
  }')
if [ -n "$recovery_events" ]; then
  print_event "$recovery_start" "$recovery_events" 'after removal'
else
  printf 'after removal: event=dc_link / event=dc_sync not observed\n'
fi
report "$stage" "$recovery_ok"
printf 'result: %s checks failed\n' "$failed"
completed=1
if [ "$failed" -ne 0 ]; then exit 1; fi
