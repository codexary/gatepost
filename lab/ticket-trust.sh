#!/bin/sh
set -eu
export LC_ALL=C
umask 077
cd "$(dirname "$0")/.."
compose='docker compose -f lab/compose.yaml'
stage=readiness
failed=0
completed=0
cut=0
changed=0
journal_changed=0
hub_backup=
gate_backup=
tag=ticket-trust-$$
tickets=/tickets/tickets.txt
local_tickets=/var/lib/gatepost/tickets.txt
source_tickets=lab/keys/generated/tickets.txt

run() {
  service=$1
  shift
  $compose exec -T "$service" env LC_ALL=C "$@"
}

# The router keeps running while the hub restarts; all log clocks use epoch time.
now_ms() {
  ns=$(run router date +%s%N) || return 1
  printf '%s\n' "$((ns / 1000000))"
}

read_logs() {
  logs=$($compose logs --no-color --no-log-prefix "$1")
}

line_count() {
  printf '%s\n' "$logs" | awk 'END { print NR + 0 }'
}

# Print every relevant line, replacing only its absolute timestamp with elapsed time.
# These events contain state, counts and ticket ids or lengths, never signed barcodes.
evidence() {
  printf '%s\n' "$logs" | awk -v service="$1" -v first="$2" -v start="$started" '
    NR > first && (/event=(ticket_[^ ]+|tickets|hub_link|scan|offline_[^ ]+|operation_failed)( |$)/ ||
                   /^listening=/ || /^(ACCEPT|REJECT)$/) {
      if ($1 ~ /^time=[0-9]+$/) {
        split($1, stamp, "=")
        sub(/^time=[0-9]+/, sprintf("after=%.3fs", (stamp[2] / 1000 - start) / 1000))
      }
      print service ": " $0
    }'
}

online() {
  printf '%s\n' "$logs" | awk '
    /event=hub_link / {
      for (i = 1; i <= NF; i++) if ($i ~ /^state=/) state = $i
    }
    END { exit state != "state=online" }'
}

installed() {
  printf '%s\n' "$logs" | awk -v first="$1" -v count="count=$2" '
    NR > first && $3 == "event=ticket_reload" { latest = $4 " " $5 }
    END { exit latest != "state=complete " count }'
}

list_matches() {
  run "$1" sh -s -- "$local_tickets" "$2" "$3" <<'SH'
set -eu
path=$1
expected=$2
[ "$(readlink /proc/1/exe)" = /src/build/debug/gated ]
actual=$(sha256sum "$path")
[ "${actual%% *}" = "$expected" ]
if [ "$3" -eq 1 ]; then
  [ -f "$path.etag" ]
  [ "$(cat "$path.etag")" = "\"$expected\"" ]
fi
SH
}

signed_mode() {
  run "$1" sh -s <<'SH'
set -eu
[ "$(readlink /proc/1/exe)" = /src/build/debug/gated ]
keys=$(tr '\000' '\n' < /proc/1/environ | sed -n 's/^GATEPOST_PUBLIC_KEYS=//p')
event=$(tr '\000' '\n' < /proc/1/environ | sed -n 's/^GATEPOST_EVENT_ID=//p')
test -n "$keys"
test "$event" = event7
test -r "$keys"
# Print only the variable names and key id, never the public key bytes.
awk -F: '
  $1 == "season1" && length($2) == 64 { found++ }
  END { exit found != 1 || NR != 1 }
' "$keys"
printf 'GATEPOST_PUBLIC_KEYS readable; GATEPOST_EVENT_ID set; key-id=season1\n'
SH
}

wait_gate() {
  waiting_gate=$1
  expected_hash=$2
  expected_count=$3
  first_line=$4
  deadline=$5
  require_reload=${6:-1}
  while :; do
    read_logs "$waiting_gate" || return 1
    gate_ready=0
    if list_matches "$waiting_gate" "$expected_hash" 1 &&
        { [ "$require_reload" -eq 0 ] || installed "$first_line" "$expected_count"; } &&
        run "$waiting_gate" python3 -c '
import socket
import sys
try:
    with socket.create_connection(("10.77.20.10", 7000), timeout=1):
        pass
except OSError:
    sys.exit(1)
'; then
      gate_ready=1
    fi
    observed=$(now_ms) || return 1
    if [ "$gate_ready" -eq 1 ] && [ "$observed" -le "$deadline" ]; then
      printf '%s local list SHA-256 matches hub; gated running; hub port reachable: ok\n' "$waiting_gate"
      evidence "$waiting_gate" "$first_line"
      return 0
    fi
    if [ "$observed" -ge "$deadline" ]; then
      evidence "$waiting_gate" "$first_line"
      return 1
    fi
  done
}

restart_hub() {
  read_logs hub || return 1
  hub_first=$(line_count) || return 1
  hub_now=$(now_ms) || return 1
  hub_deadline=$((hub_now + 60000))
  $compose restart hub || return 1
  while :; do
    read_logs hub || return 1
    hub_now=$(now_ms) || return 1
    if printf '%s\n' "$logs" | awk -v first="$hub_first" '
        NR > first && /^listening=0.0.0.0:7000 / { found = 1 }
        END { exit !found }'; then
      evidence hub "$hub_first"
      [ "$hub_now" -le "$hub_deadline" ] || return 1
      return 0
    fi
    if [ "$hub_now" -ge "$hub_deadline" ]; then
      evidence hub "$hub_first"
      return 1
    fi
  done
}

remove_cut() {
  if [ "$cut" -eq 0 ]; then return 0; fi
  run router sh -s -- "$tag" <<'SH'
set -eu
set -- FORWARD -s 10.77.10.11/32 -d 10.77.20.10/32 -p tcp --dport 7000 \
  -m comment --comment "$1" -j DROP
status=0
iptables -w -C "$@" 2>/dev/null || status=$?
case "$status" in
  0) iptables -w -D "$@" ;;
  1) iptables -w -S FORWARD >/dev/null ;;
  *) exit "$status" ;;
esac
SH
}

restore_journal() {
  if [ "$journal_changed" -eq 0 ]; then return 0; fi
  # Do this while gate1 is still cut off, before its next automatic report upload.
  run gate1 sh -s -- "$gate_backup" <<'SH'
set -eu
if [ -f "$1/offline.log" ]; then
  cp -p "$1/offline.log" /var/lib/gatepost/offline.log
  cmp "$1/offline.log" /var/lib/gatepost/offline.log
else
  test -f "$1/absent"
  rm -f /var/lib/gatepost/offline.log
fi
SH
}

restore_tickets() {
  if [ "$changed" -eq 0 ]; then return 0; fi
  # Keep the inode: the hub has this file bind-mounted read-only.
  cat "$hub_backup/tickets.txt" > "$source_tickets" || return 1
  cmp "$hub_backup/tickets.txt" "$source_tickets"
}

cleanup() {
  status=$?
  trap - 0
  trap '' HUP INT TERM
  if [ "$completed" -eq 0 ]; then
    printf '%s: FAIL (setup or command failed)\n' "$stage" >&2
    failed=$((failed + 1))
  fi
  restored=1
  cleanup_gate1_first=0
  cleanup_gate2_first=0
  if [ "$changed" -eq 1 ]; then
    if read_logs gate1; then cleanup_gate1_first=$(line_count); else restored=0; failed=$((failed + 1)); fi
    if read_logs gate2; then cleanup_gate2_first=$(line_count); else restored=0; failed=$((failed + 1)); fi
  fi
  if ! restore_journal; then
    printf 'cleanup offline journal: FAIL\n' >&2
    failed=$((failed + 1))
    restored=0
  fi
  if ! restore_tickets; then
    printf 'cleanup hub ticket file: FAIL\n' >&2
    failed=$((failed + 1))
    restored=0
  fi
  if [ "$changed" -eq 1 ]; then
    if ! restart_hub; then
      printf 'cleanup hub restart: FAIL\n' >&2
      failed=$((failed + 1))
      restored=0
    fi
  fi
  if ! remove_cut; then
    printf 'cleanup router rule: FAIL\n' >&2
    failed=$((failed + 1))
    restored=0
  fi
  if [ "$changed" -eq 1 ] && [ "$restored" -eq 1 ]; then
    if recovery_now=$(now_ms); then
      recovery_deadline=$((recovery_now + 90000))
      for gate in gate1 gate2; do
        case "$gate" in
          gate1) cleanup_first=$cleanup_gate1_first ;;
          gate2) cleanup_first=$cleanup_gate2_first ;;
        esac
        # Force a reload log even if this gate never fetched the injected list.
        if run "$gate" sh -c '[ "$(readlink /proc/1/exe)" = /src/build/debug/gated ] && kill -HUP 1' &&
            wait_gate "$gate" "$original_hash" "$original_count" "$cleanup_first" "$recovery_deadline"; then
          printf 'cleanup %s original list and gated running: ok\n' "$gate"
        else
          printf 'cleanup %s original list and gated running: FAIL\n' "$gate" >&2
          failed=$((failed + 1))
          restored=0
        fi
      done
    else
      printf 'cleanup recovery clock: FAIL\n' >&2
      failed=$((failed + 1))
      restored=0
    fi
  fi
  # Keep backups available if recovery failed; never discard the only original.
  if [ "$restored" -eq 1 ]; then
    if [ -n "$hub_backup" ] && ! rm -r "$hub_backup"; then
      printf 'cleanup hub backup: FAIL\n' >&2
      failed=$((failed + 1))
    fi
    if [ -n "$gate_backup" ] && ! run gate1 rm -r "$gate_backup"; then
      printf 'cleanup gate backup: FAIL\n' >&2
      failed=$((failed + 1))
    fi
  fi
  printf 'result: %s checks failed\n' "$failed"
  if [ "$failed" -ne 0 ]; then status=1; fi
  exit "$status"
}
trap cleanup 0
trap 'exit 1' HUP INT TERM

report() {
  if [ "$1" -eq 1 ]; then
    printf '%s: ok\n' "$stage"
  else
    printf '%s: FAIL\n' "$stage"
    failed=$((failed + 1))
  fi
}

# Match gate_ticket_log_field: gated, the hub and this drill must name input alike.
# Check format only; the displayed ticket id is unauthenticated.
scan_field() {
  printf '%s\n' "$1" | awk -F'|' '
    {
      bytes += length($0) + (NR > 1)
      signed = NF == 6 && $1 == "GP1" && length($6) == 128 && $6 ~ /^[0-9a-f]+$/
      for (i = 2; i <= 5; i++)
        if (length($i) < 1 || length($i) > 63 || $i !~ /^[A-Za-z0-9-]+$/) signed = 0
      if (signed) field = "ticket=" $4
      else if (length($0) == 15 && $0 ~ /^GP-[0-9]+$/) field = "ticket=" $0
      else field = ""
    }
    END { print (NR == 1 && field != "") ? field : "length=" bytes }'
}

scan() {
  scanned=$1
  scanned_sample=$2
  scanned_field=$(scan_field "$scanned")
  read_logs gate1
  scan_first=$(line_count)
  read_logs hub
  scan_hub_first=$(line_count)
  scan_deadline=$(($(now_ms) + 10000))
  printf 'gate1 scan %s (%s)\n' "$scanned_field" "$scanned_sample"
  run gate1 sh -c 'printf "%s\n" "$1" > /proc/1/fd/0' sh "$scanned"
  scan_result=
  scan_reason=
  while :; do
    read_logs gate1
    scan_result=$(printf '%s\n' "$logs" | awk -v first="$scan_first" '
      NR > first && /^(ACCEPT|REJECT)$/ { result = $0; count++ }
      END { if (count == 1) print result; else if (count > 1) print "AMBIGUOUS" }')
    scan_reason=$(printf '%s\n' "$logs" | awk -v first="$scan_first" '
      NR > first && /event=scan gate=gate1 .* result=REJECT reason=[^ ]+( |$)/ {
        count++
        for (i = 1; i <= NF; i++) if ($i ~ /^reason=/) reason = substr($i, 8)
      }
      END { if (count == 1) print reason; else if (count > 1) print "AMBIGUOUS" }')
    # The rejection diagnostic follows stdout; wait for both to reach the logs.
    if { [ -n "$scan_result" ] && { [ "$scan_result" != REJECT ] || [ -n "$scan_reason" ]; }; } ||
        [ "$(now_ms)" -ge "$scan_deadline" ]; then break; fi
  done
  evidence gate1 "$scan_first"
  scan_online=0
  if online; then scan_online=1; fi
  read_logs hub
  evidence hub "$scan_hub_first"
  scan_hub_seen=0
  # Match the same safe ticket/length field that the hub logs.
  if printf '%s\n' "$logs" | awk -v first="$scan_hub_first" -v field="$scanned_field" '
      NR > first && $3 == "event=scan" && $4 == "gate=gate1" && $5 == field { found = 1 }
      END { exit !found }'; then scan_hub_seen=1; fi
  if [ "$scan_hub_seen" -eq 0 ]; then
    printf 'hub: no scan line for %s\n' "$scanned_field"
  fi
  if [ "$(now_ms)" -gt "$scan_deadline" ]; then scan_result=TIMEOUT; fi
  printf 'gate1 %s result=%s reason=%s (%s)\n' \
    "$scanned_field" "${scan_result:-TIMEOUT}" "$scan_reason" "$scanned_sample"
}

printf 'kernel='
run router uname -srm
started=$(now_ms)
ready_deadline=$((started + 90000))
original_hash=$(run hub sha256sum "$tickets")
original_hash=${original_hash%% *}
original_count=$(run hub awk 'END { print NR }' "$tickets")
for gate in gate1 gate2; do
  # Startup can install the list before the main loop and emit no reload event.
  wait_gate "$gate" "$original_hash" "$original_count" 0 "$ready_deadline" 0
  printf '%s signed mode: ' "$gate"
  signed_mode "$gate"
  read_logs "$gate"
  ready_first=$(line_count)
  run "$gate" sh -c 'kill -HUP "$1"' sh 1
  wait_gate "$gate" "$original_hash" "$original_count" "$ready_first" "$ready_deadline"
done
printf 'readiness: ok\n'

stage='add tickets the data centre did not issue'
hub_backup=$(mktemp -d lab/keys/generated/.ticket-trust.XXXXXX)
cp -p "$source_tickets" "$hub_backup/tickets.txt"
run hub cat "$tickets" > "$hub_backup/mounted.txt"
cmp "$hub_backup/tickets.txt" "$hub_backup/mounted.txt"
gate_backup=$(run gate1 mktemp -d /tmp/ticket-trust.XXXXXX)
run gate1 sh -s -- "$gate_backup" <<'SH'
set -eu
if [ -f /var/lib/gatepost/offline.log ]; then
  cp -p /var/lib/gatepost/offline.log "$1/offline.log"
else
  touch "$1/absent"
fi
SH
control=$(run hub sh -s -- "$tickets" <<'SH'
set -eu
reports=/var/lib/gatepost/reports.log
if [ ! -f "$reports" ]; then reports=/dev/null; fi
awk '
  FILENAME == ARGV[1] { used[$3] = 1; next }
  /^GP1\|season1\|event7\|/ && !($0 in used) { print; exit }
' "$reports" "$1"
SH
)
[ -n "$control" ]
# Rejected barcodes never enter used state, so each entry is scanned in both conditions.
unsigned_ticket=$(run hub awk '
  { present[$0] = 1 }
  END {
    for (n = 999999999999; n >= 999999000000 && !found; n--) {
      ticket = sprintf("GP-%012.0f", n)
      if (!(ticket in present)) { print ticket; found++ }
    }
    if (!found) exit 1
  }' "$tickets")
# Alter one character of the signed seat field, keeping its signature unchanged.
changed_ticket=$(printf '%s\n' "$control" | awk -F'|' 'BEGIN { OFS = "|" }
  { $5 = (substr($5, 1, 1) == "x" ? "y" : "x") substr($5, 2); print }')
# Only this disposable signer sees the lab secret; gates and the hub never mount it.
foreign_ticket=$(printf '%s\n' "$control" | awk -F'|' '{ print "event8," $4 "," $5 }' |
  docker run --rm -i --user "$(id -u):$(id -g)" \
    -v "$PWD/lab/keys/generated/signing-secret.hex:/signing-secret.hex:ro" \
    gatepost-venue:local sh -c '
      set -eu
      umask 077
      cat > /tmp/event8.csv
      exec /src/build/debug/ticket_sign sign /signing-secret.hex season1 /tmp/event8.csv')
test -n "$foreign_ticket"
for ticket in "$unsigned_ticket" "$changed_ticket" "$foreign_ticket"; do
  run hub sh -s -- "$tickets" "$ticket" <<'SH'
set -eu
status=0
grep -Fxq "$2" "$1" || status=$?
test "$status" -eq 1
SH
done
read_logs gate1
install_first=$(line_count)
changed=1
# Append through the host path; the hub's mount remains read-only and keeps this inode.
printf '%s\n%s\n%s\n' "$unsigned_ticket" "$changed_ticket" "$foreign_ticket" >> "$source_tickets"
new_hash=$(run hub sha256sum "$tickets")
new_hash=${new_hash%% *}
# The admission store is loaded only at startup; /tickets reads the file on each GET.
restart_hub
stage='gate1 installs the changed list'
install_deadline=$(($(now_ms) + 60000))
wait_gate gate1 "$new_hash" "$((original_count + 3))" "$install_first" "$install_deadline"
printf '%s: ok\n' "$stage"

stage='control: a signed ticket for this event is accepted'
scan "$control" control
if [ "$scan_result" != ACCEPT ] || [ "$scan_online" -ne 1 ] ||
    [ -n "$scan_reason" ] || [ "$scan_hub_seen" -ne 1 ]; then exit 1; fi
report 1

for kind in unsigned changed foreign; do
  case "$kind" in
    unsigned)
      stage='1: a ticket the data centre did not issue is rejected with the hub reachable'
      ticket=$unsigned_ticket; expected_reason=malformed; sample='not issued by the data centre' ;;
    changed)
      stage='3: a changed signed part is rejected with the hub reachable'
      ticket=$changed_ticket; expected_reason=signature_invalid; sample='seat changed after signing' ;;
    foreign)
      stage='5: a ticket for event8 is rejected with the hub reachable'
      ticket=$foreign_ticket; expected_reason=event_mismatch; sample='signed for event8' ;;
  esac
  scan "$ticket" "$sample"
  check_ok=0
  if [ "$scan_result" = REJECT ] && [ "$scan_online" -eq 1 ] &&
      [ "$scan_reason" = "$expected_reason" ] && [ "$scan_hub_seen" -eq 0 ]; then check_ok=1; fi
  report "$check_ok"
done

stage='gate1 goes offline'
# Register before insertion so an interruption still removes a partially applied cut.
cut=1
run router iptables -w -I FORWARD -s 10.77.10.11/32 -d 10.77.20.10/32 \
  -p tcp --dport 7000 -m comment --comment "$tag" -j DROP

journal_changed=1
# Re-scan the used control to exercise the cut without adding an offline admission.
# Only a local decision says already_used; a reachable hub's REJECT says hub_rejected.
scan "$control" control
if [ "$scan_result" != REJECT ] || [ "$scan_reason" != already_used ] ||
    [ "$scan_hub_seen" -ne 0 ]; then exit 1; fi
report 1
for kind in unsigned changed foreign; do
  case "$kind" in
    unsigned)
      stage='2: a ticket the data centre did not issue is rejected with the hub unreachable'
      ticket=$unsigned_ticket; expected_reason=malformed; sample='not issued by the data centre' ;;
    changed)
      stage='4: a changed signed part is rejected with the hub unreachable'
      ticket=$changed_ticket; expected_reason=signature_invalid; sample='seat changed after signing' ;;
    foreign)
      stage='6: a ticket for event8 is rejected with the hub unreachable'
      ticket=$foreign_ticket; expected_reason=event_mismatch; sample='signed for event8' ;;
  esac
  scan "$ticket" "$sample"
  check_ok=0
  if [ "$scan_result" = REJECT ] && [ "$scan_hub_seen" -eq 0 ] &&
      [ "$scan_reason" = "$expected_reason" ]; then check_ok=1; fi
  report "$check_ok"
done
completed=1
