#!/bin/sh
# Check that two failures notify the venue through its own mail service.
set -eu
export LC_ALL=C
umask 077
cd "$(dirname "$0")/.."

compose='docker compose -f lab/compose.yaml'
tag=dc-alert-$$
work=
router_if=
backup_if=
cut_registered=0
judged=0
mismatch_reported=0

now() { date +%s; }
run() { service=$1; shift; $compose exec -T "$service" env LC_ALL=C "$@"; }
logs() { $compose logs --no-color --no-log-prefix hub; }
mismatch() { mismatch_reported=1; printf 'environment mismatch: %s\n' "$1" >&2; exit 2; }

watcher_pids() {
  run hub sh -s <<'SH'
watchers=
for path in /proc/[0-9]*/cmdline; do
  [ -r "$path" ] || continue
  args=$(tr '\000' ' ' < "$path")
  case "$args" in
    'sh /src/lab/uplink-watch.sh ' | '/bin/sh /src/lab/uplink-watch.sh ')
      pid=${path#/proc/}
      watchers="$watchers ${pid%/cmdline}"
      ;;
  esac
done
for pid in $watchers; do
  parent=$(awk '$1 == "PPid:" { print $2; exit }' "/proc/$pid/status" 2>/dev/null) || continue
  case " $watchers " in
    *" $parent "*) ;;
    *) printf '%s\n' "$pid" ;;
  esac
done
SH
}

watcher_count() {
  pids=$(watcher_pids) || return 1
  printf '%s\n' "$pids" | awk 'NF { n++ } END { print n + 0 }'
}
latest_dc_state() {
  logs | awk '$3 == "event=dc_link" && $4 ~ /^state=/ { state=substr($4,7) }
    END { print state }'
}
state_since() {
  logs | awk -v start="$1" -v state="state=$2" '
    $1 ~ /^time=[0-9]+$/ && $3 == "event=dc_link" && $4 == state {
      split($1, stamp, "=")
      if (stamp[2] / 1000000 >= start) found=1
    }
    END { exit !found }'
}
wait_state() {
  start=$1; state=$2; limit=$3
  deadline=$(( $(now) + limit ))
  while :; do
    if state_since "$start" "$state"; then return 0; fi
    [ "$(now)" -lt "$deadline" ] || return 1
    sleep 1
  done
}
wait_hub() {
  deadline=$(( $(now) + 60 ))
  until run hub curl -fsS --max-time 2 -H 'Host: hub.venue.lan' \
      http://10.77.20.10:8081/status >/dev/null 2>&1; do
    [ "$(now)" -lt "$deadline" ] || return 1
    sleep 1
  done
}
mail_snapshot() {
  run hub curl -fsS --max-time 3 http://10.77.20.25:8025/api/v1/messages > "$1" &&
    python3 - "$1" <<'PY'
import json, sys
with open(sys.argv[1], encoding='utf-8') as source:
    data = json.load(source)
assert isinstance(data['messages'], list)
assert all(isinstance(item['ID'], str) for item in data['messages'])
PY
}
interface() {
  run "$1" ip -o -4 addr show | awk -v address="$2" '
    $4 == address { sub(/@.*/, "", $2); dev=$2; count++ }
    END { if (count != 1) exit 1; print dev }'
}

rule() {
  service=$1; dev=$2; action=$3; kind=$4
  run "$service" sh -s -- "$dev" "$tag" "$action" "$kind" <<'SH'
set -eu
dev=$1; tag=$2; action=$3; kind=$4
case "$kind" in
  input) set -- INPUT -i "$dev" ;;
  output) set -- OUTPUT -o "$dev" ;;
  forward_in) set -- FORWARD -i "$dev" ;;
  forward_out) set -- FORWARD -o "$dev" ;;
  *) exit 1 ;;
esac
if [ "$action" = add ]; then
  iptables -w -I "$@" -m comment --comment "$tag" -j DROP
elif [ "$action" = check ]; then
  iptables -w -C "$@" -m comment --comment "$tag" -j DROP
else
  status=0
  iptables -w -C "$@" -m comment --comment "$tag" -j DROP 2>/dev/null || status=$?
  case "$status" in
    0) iptables -w -D "$@" -m comment --comment "$tag" -j DROP ;;
    1) iptables -w -S "$1" >/dev/null ;;
    *) exit "$status" ;;
  esac
fi
SH
}
remove_cut() {
  [ "$cut_registered" -eq 1 ] || return 0
  bad=0
  for entry in "router:$router_if" "backup-router:$backup_if"; do
    service=${entry%%:*}; dev=${entry#*:}
    [ -n "$dev" ] || continue
    for kind in input output forward_in forward_out; do
      rule "$service" "$dev" remove "$kind" || bad=1
    done
    if ! run "$service" iptables -w -S | awk -v tag="$tag" '
        index($0, "--comment " tag " ") { found=1 }
        END { exit found }'; then bad=1; fi
  done
  if [ "$bad" -eq 0 ]; then cut_registered=0; fi
  return "$bad"
}
observe_logs() {
  logs | awk -v start="$1" -v end="$2" '
    $1 ~ /^time=[0-9]+$/ &&
    ($3 == "event=dc_link" || $3 == "event=dc_sync" ||
     $3 == "event=uplink" || $3 == "event=mail_alert") {
      split($1, stamp, "=")
      second=stamp[2] / 1000000
      if (second >= start && second <= end) {
        sub(/^time=[0-9]+[[:space:]]*/, "")
        print "observation: hub " $0
      }
    }'
}
observe_mail() {
  python3 - "$1" "$2" "$3" "$4" "$5" <<'PY'
import datetime, json, sys

before, after, subject, start, count_path = sys.argv[1:]
with open(before, encoding='utf-8') as source:
    seen = {item['ID'] for item in json.load(source)['messages']}
with open(after, encoding='utf-8') as source:
    fresh = [item for item in json.load(source)['messages'] if item['ID'] not in seen]

def addresses(value):
    if isinstance(value, dict):
        return [value.get('Address', '')]
    if isinstance(value, list):
        return sum((addresses(item) for item in value), [])
    return [str(value)]

count = 0
if not fresh:
    print('observation: new Mailpit messages: none')
for item in fresh:
    sender = ', '.join(addresses(item.get('From', '')))
    recipient = ', '.join(addresses(item.get('To', '')))
    created = item.get('Created', item.get('Date', 'unknown'))
    try:
        timestamp = datetime.datetime.fromisoformat(str(created).replace('Z', '+00:00'))
        elapsed = f'{timestamp.timestamp() - float(start):.1f} s'
        in_window = float(start) <= timestamp.timestamp() <= float(start) + 20
    except (ValueError, TypeError):
        elapsed = 'unavailable'
        in_window = True
    print(f'observation: new mail Subject={item.get("Subject", "")} '
          f'From={sender} To={recipient} time={created} after={elapsed}')
    if (in_window and item.get('Subject') == subject and
            'manager@elsworne.example' in addresses(item.get('To', '')) and
            'alerts@elsworne.example' in addresses(item.get('From', ''))):
        count += 1
with open(count_path, 'w', encoding='ascii') as target:
    target.write(f'{count}\n')
PY
}
wait_window() {
  deadline=$(( $1 + 20 ))
  while [ "$(now)" -lt "$deadline" ]; do sleep 1; done
}
cleanup() {
  status=$?
  trap - 0
  trap '' HUP INT TERM
  if remove_cut; then
    printf 'cleanup: routers restored ok\n'
  else
    printf 'cleanup: routers restored FAIL\n' >&2
    status=2
  fi
  restart_start=$(now)
  if $compose restart hub >/dev/null && wait_hub &&
      wait_state "$restart_start" connected 30 &&
      [ "$(latest_dc_state)" = connected ] &&
      [ "$(watcher_count)" -eq 1 ]; then
    printf 'cleanup: hub restarted with uplink watcher ok\n'
  else
    printf 'cleanup: hub restarted with uplink watcher FAIL\n' >&2
    status=2
  fi
  if [ -n "$work" ] && ! rm -r "$work"; then
    printf 'cleanup: temporary files FAIL\n' >&2
    status=2
  fi
  if [ "$judged" -eq 0 ] && [ "$mismatch_reported" -eq 0 ]; then
    printf 'environment mismatch: unexpected error\n' >&2
    status=2
  fi
  exit "$status"
}
trap cleanup 0
trap 'exit 2' HUP INT TERM

command -v docker >/dev/null 2>&1 || mismatch 'docker unavailable'
command -v python3 >/dev/null 2>&1 || mismatch 'python3 unavailable'
work=$(mktemp -d "${TMPDIR:-/tmp}/dc-alert.XXXXXX") || mismatch 'temporary directory'
running=$($compose ps --status running --services) || mismatch 'lab services unavailable'
for service in hub router backup-router mail; do
  printf '%s\n' "$running" | grep -qx "$service" || mismatch "$service is not running"
done
wait_hub || mismatch 'hub does not serve'
mail_snapshot "$work/a.before" || mismatch 'Mailpit API unavailable from hub'
[ "$(latest_dc_state)" = connected ] || mismatch 'data centre is not connected before cut'
router_if=$(interface router 10.77.30.2/24) || mismatch 'router data-centre interface'
backup_if=$(interface backup-router 10.77.30.3/24) || mismatch 'backup-router data-centre interface'

# Detection takes at most 5 s (2 s connect timeout + 3 s pause); the watcher
# checks each second. The 10 s alert threshold, 1 s alert loop and 4 s mail
# submission allowance used by mail-alert.sh give 5 + 10 + 1 + 4 = 20 s.
cut_registered=1
for entry in "router:$router_if" "backup-router:$backup_if"; do
  service=${entry%%:*}; dev=${entry#*:}
  for kind in input output forward_in forward_out; do
    rule "$service" "$dev" add "$kind" || mismatch 'data-centre cut rules were not inserted'
    rule "$service" "$dev" check "$kind" || mismatch 'data-centre cut rule could not be verified'
  done
done
cut_start=$(now)
printf 'fault: data centre cut at router and backup-router\n'
wait_state "$cut_start" failed 10 || mismatch 'hub did not log failed data-centre link within 10 s'
wait_window "$cut_start"
cut_end=$(now)
mail_snapshot "$work/a.after" || mismatch 'Mailpit API unavailable after data-centre cut'
observe_mail "$work/a.before" "$work/a.after" 'Data centre unreachable' "$cut_start" "$work/a.count" || mismatch 'Mailpit messages could not be read'
observe_logs "$cut_start" "$cut_end" || mismatch 'hub logs unavailable after data-centre cut'

restore_start=$(now)
remove_cut || mismatch 'router rules could not be restored between cases'
wait_state "$restore_start" connected 30 || mismatch 'hub did not reconnect after router restoration'
mail_snapshot "$work/b.before" || mismatch 'Mailpit API unavailable before watcher kill'
pids=$(watcher_pids) || mismatch 'watcher process list unavailable'
[ "$(printf '%s\n' "$pids" | awk 'NF { n++ } END { print n + 0 }')" -eq 1 ] || mismatch 'expected exactly one uplink watcher'
kill_start=$(now)
run hub sh -c 'kill -KILL "$1"' sh "$pids" || mismatch 'uplink watcher could not be killed'
gone_deadline=$(( $(now) + 3 ))
while :; do
  count=$(watcher_count) || mismatch 'watcher process list unavailable after SIGKILL'
  [ "$count" -ne 0 ] || break
  [ "$(now)" -lt "$gone_deadline" ] || mismatch 'uplink watcher remained after SIGKILL'
  sleep 1
done
printf 'fault: uplink watcher killed\n'
wait_window "$kill_start"
kill_end=$(now)
mail_snapshot "$work/b.after" || mismatch 'Mailpit API unavailable after watcher kill'
observe_mail "$work/b.before" "$work/b.after" 'Uplink watcher stopped' "$kill_start" "$work/b.count" || mismatch 'Mailpit messages could not be read'
observe_logs "$kill_start" "$kill_end" || mismatch 'hub logs unavailable after watcher kill'

a_count=$(cat "$work/a.count")
b_count=$(cat "$work/b.count")
failed=0
case "$a_count" in
  1) : ;;
  0) printf 'result: data centre alert FAIL (no "Data centre unreachable" mail to manager@elsworne.example within 20 s)\n'; failed=1 ;;
  *) printf 'result: data centre alert FAIL (more than one "Data centre unreachable" mail within 20 s)\n'; failed=1 ;;
esac
case "$b_count" in
  1) : ;;
  0) printf 'result: uplink watcher alert FAIL (no "Uplink watcher stopped" mail to manager@elsworne.example within 20 s)\n'; failed=1 ;;
  *) printf 'result: uplink watcher alert FAIL (more than one "Uplink watcher stopped" mail within 20 s)\n'; failed=1 ;;
esac
judged=1
if [ "$failed" -eq 0 ]; then
  printf 'result: data centre and uplink watcher alerts ok\n'
  exit 0
fi
exit 1
