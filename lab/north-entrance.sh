#!/bin/sh
# Reproduce a stale north entrance list behind a path-MTU black hole.
set -eu
export LC_ALL=C
umask 077
cd "$(dirname "$0")/.."

mismatch_reported=0
mismatch() { mismatch_reported=1; printf 'environment mismatch: %s\n' "$1"; exit 2; }
case ${MTU:-1400} in
  1200|1400) mtu=${MTU:-1400} ;;
  *) mismatch 'MTU must be 1200 or 1400' ;;
esac

compose='docker compose -f lab/compose.yaml'
. lab/season-extra.sh
backup=
changed=0
mtu_changed=0
iface=
original_mtu=
served_first=0
judged=0
offline_recorded=0

run() { service=$1; shift; $compose exec -T "$service" env LC_ALL=C "$@"; }
logs() { $compose logs --no-color --no-log-prefix "$1"; }
lines() { logs "$1" | awk 'END { print NR + 0 }'; }
now() { date +%s; }
route() { run hub ip route get "$1"; }
metric() {
  run hub curl -fsS -H 'Host: hub.venue.lan' http://10.77.20.10:8081/metrics |
    awk '/^gatepost_http_requests_total\{route="tickets",/ { print }'
}
latest_link() {
  logs "$1" | awk -v first="$2" 'NR > first && /event=hub_link / {
    for (i=1; i<=NF; i++) if ($i ~ /^state=/) state=substr($i,7)
  } END { print state }'
}
hub_saw_gate() {
  logs hub | awk -v first="$2" -v gate="event=connection_close gate=$1 " 'NR > first && index($0, gate) { found=1 } END { exit !found }'
}
list_hash() { run "$1" sha256sum /var/lib/gatepost/tickets.txt | awk '{ print $1 }'; }
gate_etag() { run "$1" cat /var/lib/gatepost/tickets.txt.etag 2>/dev/null || :; }
scan() {
  gate=$1; barcode=$2; id=$3
  first=$(lines "$gate")
  printf 'scan: %s ticket=%s\n' "$gate" "$id"
  run "$gate" sh -c 'printf "%s\n" "$1" > /proc/1/fd/0' sh "$barcode" || :
  scan_deadline=$(( $(now) + 8 ))
  scan_result=
  scan_reason=
  while :; do
    sample=$(logs "$gate" | awk -v first="$first" -v gate="$gate" -v id="ticket=$id" '
      NR > first && /^(ACCEPT|REJECT)$/ { result=$0; decisions++ }
      NR > first && /event=scan / && index($0,"gate=" gate " ") && index($0 " ",id " ") {
        for (i=1;i<=NF;i++) if ($i ~ /^reason=/) reason=substr($i,8)
      }
      END { if (decisions == 1) print result, reason; else if (decisions > 1) print "AMBIGUOUS" }')
    scan_result=${sample%% *}
    if [ "$sample" = "$scan_result" ]; then scan_reason=; else scan_reason=${sample#* }; fi
    if [ -n "$scan_result" ] && { [ "$scan_result" != REJECT ] || [ -n "$scan_reason" ]; }; then break; fi
    [ "$(now)" -lt "$scan_deadline" ] || break
    sleep 1
  done
  printf 'scan: %s ticket=%s result=%s reason=%s\n' "$gate" "$id" "${scan_result:-TIMEOUT}" "$scan_reason"
}
restore_journal() {
  [ -n "$backup" ] || return 0
  if [ -f "$backup/north1.absent" ]; then
    run north1 rm -f /var/lib/gatepost/offline.log
  elif [ -f "$backup/north1.offline" ]; then
    run north1 sh -c 'cat > /var/lib/gatepost/offline.log' < "$backup/north1.offline" &&
      run north1 cmp - /var/lib/gatepost/offline.log < "$backup/north1.offline"
  fi
}
cleanup() {
  status=$?
  trap - 0
  trap '' HUP INT TERM
  bad=0
  icmp_ok=1
  # The drill never touches the router's firewall; an unchanged OUTPUT chain proves it.
  if [ -n "$backup" ]; then
    if ! run router iptables -S OUTPUT > "$backup/output.after" ||
        ! cmp -s "$backup/output.before" "$backup/output.after"; then icmp_ok=0; bad=1; fi
  fi
  if [ "$mtu_changed" -eq 1 ]; then
    if ! run router ip link set dev "$iface" mtu "$original_mtu"; then mtu_ok=0; bad=1; fi
  fi
  if [ -n "$iface" ]; then
    current=$(run router cat "/sys/class/net/$iface/mtu" 2>/dev/null || :)
    if [ "${mtu_ok:-1}" -eq 1 ] && [ "$current" = "$original_mtu" ]; then
      printf 'cleanup: router mtu %s ok\n' "$original_mtu"
    else
      printf 'cleanup: router mtu FAIL\n' >&2; bad=1
    fi
  fi
  if [ -n "$backup" ]; then
    if [ "$icmp_ok" -eq 1 ]; then
      printf 'cleanup: router firewall unchanged ok\n'
    else
      printf 'cleanup: router firewall unchanged FAIL\n' >&2
    fi
  fi
  if [ -n "$backup" ]; then
    if ! restore_journal; then printf 'cleanup: north1 offline journal FAIL\n' >&2; bad=1; fi
    if [ "$changed" -eq 1 ]; then
      cleanup_hub_first=$(season_hub_lines)
      if season_extra_replace "$backup/season-extra.txt" &&
          cmp -s "$backup/season-extra.txt" "$season_extra"; then
        printf 'cleanup: data centre extra tickets restored ok\n'
      else
        printf 'cleanup: data centre extra tickets FAIL\n' >&2; bad=1
      fi
      if ! season_wait_hub "$cleanup_hub_first" "$original_count" "$original_hash" "$(( $(now) + 90 ))"; then
        printf 'cleanup: hub original list FAIL\n' >&2; bad=1
      fi
      # The hub keeps a learned path MTU on the route's next hop; the north route has its own metric (lab/compose.yaml),
      # so removing and re-adding it also forgets that MTU.
      # ip route flush cache needs a writable /proc/sys, which the lab containers do not have.
      if ! run hub ip route del 10.77.11.0/24 via 10.77.20.2 metric 10 ||
          ! run hub ip route add 10.77.11.0/24 via 10.77.20.2 metric 10; then
        printf 'cleanup: hub north route refresh FAIL\n' >&2; bad=1
      fi
      # Reload north1's in-memory used flags from the restored offline journal.
      if [ "$offline_recorded" -eq 1 ] && ! $compose restart north1; then
        printf 'cleanup: north1 restart FAIL\n' >&2; bad=1
      fi
      recovery_deadline=$(( $(now) + 90 ))
      recovered=' '
      recovered_count=0
      # Each periodic link check opens and closes a HELLO/CONFIG connection, once per second.
      # Require contact after cleanup started and the original list before the shared deadline.
      while [ "$(now)" -lt "$recovery_deadline" ]; do
        for gate in gate1 gate2 north1 north2; do
          case "$recovered" in *" $gate "*) continue ;; esac
          if [ "$(list_hash "$gate")" = "$original_hash" ] &&
              [ "$(gate_etag "$gate")" = "\"$original_hash\"" ] &&
              hub_saw_gate "$gate" "$cleanup_hub_first"; then
            recovered="$recovered$gate "
            recovered_count=$((recovered_count + 1))
          fi
        done
        [ "$recovered_count" -ne 4 ] || break
        sleep 1
      done
      for gate in gate1 gate2 north1 north2; do
        case "$recovered" in
        *" $gate "*)
          printf 'cleanup: %s online with original list ok\n' "$gate"
          ;;
        *)
          printf 'cleanup: %s online with original list FAIL\n' "$gate" >&2; bad=1
          ;;
        esac
      done
    fi
    if route 10.77.11.11 > "$backup/route11.after" &&
        route 10.77.11.12 > "$backup/route12.after" &&
        cmp -s "$backup/route11.before" "$backup/route11.after" &&
        cmp -s "$backup/route12.before" "$backup/route12.after" &&
        ! grep -q ' mtu ' "$backup/route11.after" "$backup/route12.after"; then
      printf 'cleanup: hub route cache ok\n'
    else
      printf 'cleanup: hub route cache FAIL\n' >&2; bad=1
    fi
  fi
  if [ "$bad" -ne 0 ]; then
    [ -z "$backup" ] || printf 'cleanup: backup=%s/season-extra.txt\n' "$backup" >&2
    status=2
  elif [ -n "$backup" ]; then
    if ! rm -r "$backup"; then
      printf 'cleanup: backup removal FAIL\n' >&2
      printf 'cleanup: backup=%s/season-extra.txt\n' "$backup" >&2
      status=2
    fi
  fi
  if [ "$status" -ne 2 ] && [ "$judged" -eq 0 ] && [ "$mismatch_reported" -eq 0 ]; then
    printf 'environment mismatch: unexpected error\n' >&2
    status=2
  fi
  exit "$status"
}
trap cleanup 0
trap 'exit 1' HUP INT TERM

backup=$(mktemp -d lab/keys/generated/.north-entrance.XXXXXX)
cp -p "$season_extra" "$backup/season-extra.txt"
season_served_file "$backup/original.txt"
original_count=$(wc -l < "$backup/original.txt" | tr -d ' ')
[ "$original_count" -ge 20000 ] || mismatch 'hub served list has fewer than 20000 tickets'
head -n 100 "$backup/original.txt" > "$backup/first100.txt"
cmp -s lab/keys/generated/tickets.txt "$backup/first100.txt" || mismatch 'hub served first 100 tickets differ from generated tickets'
original_hash=$(sha256sum "$backup/original.txt" | awk '{ print $1 }')
[ "$(season_served_etag)" = "\"$original_hash\"" ] || mismatch 'hub served ETag differs from its list'
iface=$(run router ip -o -4 addr show | awk '$4 ~ /^10\.77\.11\.2\// { print $2 }')
[ "$(printf '%s\n' "$iface" | awk 'NF { n++ } END { print n+0 }')" -eq 1 ] || mismatch 'north router interface'
original_mtu=$(run router cat "/sys/class/net/$iface/mtu")
run router iptables -S OUTPUT > "$backup/output.before"
route 10.77.11.11 > "$backup/route11.before"
route 10.77.11.12 > "$backup/route12.before"
if run north1 test -f /var/lib/gatepost/offline.log; then
  run north1 cat /var/lib/gatepost/offline.log > "$backup/north1.offline"
else
  : > "$backup/north1.absent"
  : > "$backup/north1.offline"
fi
run hub sh -c 'test ! -f /var/lib/gatepost/reports.log || cat /var/lib/gatepost/reports.log' > "$backup/reports.log"
# Any ticket a gate has scanned in this lab may already be used, so skip every id the hub or north1 has logged.
{ logs hub; logs north1; } | grep -ao 'ticket=GP-[0-9]*' | cut -d= -f2 | sort -u > "$backup/scanned.ids"
old=$(awk 'FILENAME==ARGV[1] || FILENAME==ARGV[2] { used[$3]=1; next }
  FILENAME==ARGV[3] { seen[$1]=1; next }
  $0 ~ /^GP1\|/ && !($0 in used) { split($0, f, "|"); if (!(f[4] in seen)) { print; exit } }' \
  "$backup/reports.log" "$backup/north1.offline" "$backup/scanned.ids" "$backup/original.txt")
[ -n "$old" ] || mismatch 'no unused old ticket'
old_id=$(printf '%s\n' "$old" | cut -d '|' -f 4)

# Sign three fresh entries and append them without changing any original line.
if ! awk -F '|' '{ used[$4]=1 } END { for (n=900000000001;n<=900000000003;n++) {
  id=sprintf("GP-%012.0f",n); if (id in used) exit 1;
  printf "event7,%s,north-%d\n",id,n-900000000000
} }' "$backup/original.txt" > "$backup/new.csv"; then mismatch 'three new tickets cannot be reserved'; fi
if ! docker run --rm -i --user "$(id -u):$(id -g)" \
  -v "$PWD/lab/keys/generated/signing-secret.hex:/signing-secret.hex:ro" \
  gatepost-venue:local sh -c 'cat > /tmp/north.csv; exec /src/build/debug/ticket_sign sign /signing-secret.hex season1 /tmp/north.csv' \
  < "$backup/new.csv" > "$backup/new.txt"; then mismatch 'three new tickets were not signed'; fi
[ "$(wc -l < "$backup/new.txt")" -eq 3 ] || mismatch 'three new tickets were not signed'
new_opening=$(sed -n '1p' "$backup/new.txt")
new_gate1=$(sed -n '2p' "$backup/new.txt")
new_north=$(sed -n '3p' "$backup/new.txt")
[ "$(printf '%s\n' "$new_opening" | cut -d '|' -f 4)" = GP-900000000001 ] &&
  [ "$(printf '%s\n' "$new_gate1" | cut -d '|' -f 4)" = GP-900000000002 ] &&
  [ "$(printf '%s\n' "$new_north" | cut -d '|' -f 4)" = GP-900000000003 ] ||
  mismatch 'three new ticket ids'

# The north link already runs at this MTU, behind the router's own firewall, when the hub
# sees the newly published list; the drill sets only the link MTU and leaves the firewall as it is.
mtu_changed=1
run router ip link set dev "$iface" mtu "$mtu"
printf 'fault: router %s mtu=%s\n' "$iface" "$mtu"
printf 'observation: router OUTPUT rules for ICMP\n'
grep -- '-p icmp' "$backup/output.before" || printf 'none\n'
[ "$(run router cat "/sys/class/net/$iface/mtu")" = "$mtu" ] ||
  mismatch 'router MTU did not read back'
printf 'precondition: the data centre publishes three new tickets before doors open\n'
changed=1
hub_first=$(season_hub_lines)
season_extra_append "$backup/new.txt" || mismatch 'data centre extra tickets were not published'
cat "$backup/original.txt" "$backup/new.txt" > "$backup/expected.txt"
new_hash=$(sha256sum "$backup/expected.txt" | awk '{ print $1 }')
season_wait_hub "$hub_first" "$((original_count + 3))" "$new_hash" "$(( $(now) + 90 ))" || mismatch 'hub did not install data centre list'
# Count fetch failures only after the hub has installed the published list.
served_first=$(lines north1)
served_start=$(now)
metric > "$backup/metrics.before" || :
printf 'observation: /tickets counters after hub install\n'; cat "$backup/metrics.before"
scan north1 "$new_opening" GP-900000000001
printf 'observation: at opening north1 scans GP-900000000001: %s %s\n' "${scan_result:-TIMEOUT}" "$scan_reason"

# gated logs hub_link only when a scan asks the hub, so the old-ticket scan is what shows the link state.
hub_scan_first=$(lines hub)
scan north1 "$old" "$old_id"
if [ "$scan_result" != ACCEPT ]; then mismatch 'north1 old ticket acceptance'; fi
link_deadline=$(( $(now) + 5 ))
while ! logs hub | awk -v first="$hub_scan_first" -v id="ticket=$old_id" '
  NR > first && /event=scan gate=north1 / && index($0 " ",id " ") { seen=1 }
  END { exit !seen }'; do
  [ "$(now)" -lt "$link_deadline" ] || break
  sleep 1
done
# gated writes a hub_link line only when the state changes, so the last line in its log is the
# state this scan left; an unchanged state adds no new line.
old_link=$(latest_link north1 0)
printf 'north1 hub_link: %s\n' "${old_link:-unknown}"
if run north1 sh -c 'grep -Fqs "$1" /var/lib/gatepost/offline.log' sh "$old"; then
  offline_recorded=1
  # Remove this drill's admission while the link is still unable to upload it.
  restore_journal
fi
if [ "$mtu" -eq 1200 ]; then
  if [ "$offline_recorded" -eq 1 ]; then offline_answer=yes; else offline_answer=no; fi
  printf 'observation: old ticket accepted offline: %s\n' "$offline_answer"
fi
hub_saw_old=$(logs hub | awk -v first="$hub_scan_first" -v id="ticket=$old_id" '
  NR > first && /event=scan gate=north1 / && index($0 " ",id " ") { seen=1 }
  END { print seen+0 }')

deadline=$((served_start + 90))
gate1_installed=0
gate1_scanned=0
north_installed=0
while [ "$(now)" -lt "$deadline" ]; do
  if [ "$(list_hash gate1)" = "$new_hash" ] && [ "$(gate_etag gate1)" = "\"$new_hash\"" ]; then gate1_installed=1; fi
  if [ "$(list_hash north1)" = "$new_hash" ] && [ "$(gate_etag north1)" = "\"$new_hash\"" ]; then north_installed=1; fi
  if [ "$gate1_installed" -eq 1 ] && [ "$gate1_scanned" -eq 0 ]; then
    scan gate1 "$new_gate1" GP-900000000002
    if [ "$scan_result" != ACCEPT ] || [ "$(now)" -gt "$deadline" ]; then
      mismatch 'gate1 new ticket acceptance within 90 s'
    fi
    gate1_scanned=1
  fi
  if [ "$gate1_scanned" -eq 1 ] && [ "$north_installed" -eq 1 ]; then break; fi
  sleep 1
done
if [ "$gate1_installed" -ne 1 ]; then mismatch 'gate1 new list install'; fi
if [ "$gate1_scanned" -ne 1 ]; then mismatch 'gate1 new ticket acceptance within 90 s'; fi
scan north1 "$new_north" GP-900000000003
new_result=${scan_result:-TIMEOUT}
new_reason=$scan_reason
printf 'observation: north1 post-fault ticket_fetch lines (time removed)\n'
logs north1 | awk -v first="$served_first" 'NR > first && /event=ticket_fetch / { sub(/^time=[0-9]+ /, ""); print }'
printf 'observation: /tickets counters at end\n'
metric || :
failed=0
if [ "$old_link" != online ] || [ "$hub_saw_old" -ne 1 ]; then
  printf 'result: north1 hub link FAIL (offline during old-ticket scan)\n'
  failed=1
fi
if [ "$north_installed" -ne 1 ]; then
  printf 'result: north1 new list FAIL (not installed within 90 s; gate1 installed it)\n'
  failed=1
fi
if [ "$new_result" != ACCEPT ]; then
  printf 'result: north1 new ticket FAIL (GP-900000000003 %s)\n' "${new_reason:-$new_result}"
  failed=1
fi
judged=1
if [ "$failed" -eq 1 ]; then exit 1; fi
printf 'result: north1 ok\n'
exit 0
