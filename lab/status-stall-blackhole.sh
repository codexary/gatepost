#!/bin/sh
# Show whether a north download lost to a path-MTU black hole holds the TLS status listener.
set -eu
export LC_ALL=C
umask 077
cd "$(dirname "$0")/.."

compose='docker compose -f lab/compose.yaml'
. lab/season-extra.sh
backup=
iface=
original_mtu=
rule_removed=0
mtu_changed=0
changed=0
probe_started=0
probe_base=/tmp/status-stall-blackhole-$$
judged=0
mismatch_reported=0
rule='-A OUTPUT -p icmp -m icmp --icmp-type 3/4 -j ACCEPT'

run() { service=$1; shift; $compose exec -T "$service" env LC_ALL=C "$@"; }
logs() { $compose logs --no-color --no-log-prefix "$1"; }
lines() { logs "$1" | awk 'END { print NR + 0 }'; }
now() { date +%s; }
mismatch() { mismatch_reported=1; printf 'environment mismatch: %s\n' "$1" >&2; exit 2; }
wait_hub() {
  deadline=$(( $(now) + 60 ))
  until run hub curl -fsS --max-time 2 -H 'Host: hub.venue.lan' \
      http://10.77.20.10:8081/status >/dev/null 2>&1; do
    [ "$(now)" -lt "$deadline" ] || return 1
    sleep 1
  done
}
gate_etag() { run "$1" cat /var/lib/gatepost/tickets.txt.etag 2>/dev/null || :; }
cleanup() {
  status=$?
  trap - 0
  trap '' HUP INT TERM
  bad=0
  if [ "$probe_started" -eq 1 ]; then
    if run gate1 sh -c 'if [ -f "$1.pid" ]; then kill "$(cat "$1.pid")" 2>/dev/null || :; fi; rm -f "$1.pid" "$1.done" "$1.results"' sh "$probe_base"; then
      printf 'cleanup: gate1 probe stopped ok\n'
    else
      printf 'cleanup: gate1 probe FAIL\n' >&2; bad=1
    fi
  fi
  if [ "$mtu_changed" -eq 1 ]; then
    if run router ip link set dev "$iface" mtu "$original_mtu" &&
        [ "$(run router cat "/sys/class/net/$iface/mtu" 2>/dev/null || :)" = "$original_mtu" ]; then
      printf 'cleanup: router mtu %s ok\n' "$original_mtu"
    else
      printf 'cleanup: router mtu FAIL\n' >&2; bad=1
    fi
  fi
  if [ "$rule_removed" -eq 1 ]; then
    if run router iptables -I OUTPUT "$rule_position" -p icmp -m icmp --icmp-type 3/4 -j ACCEPT; then
      printf 'cleanup: fragmentation-needed rule restored ok\n'
    else
      printf 'cleanup: fragmentation-needed rule FAIL\n' >&2; bad=1
    fi
  fi
  if [ -n "$backup" ] && [ -f "$backup/output.before" ]; then
    if run router iptables -S OUTPUT > "$backup/output.after" &&
        cmp -s "$backup/output.before" "$backup/output.after"; then
      printf 'cleanup: router OUTPUT restored ok\n'
    else
      printf 'cleanup: router OUTPUT restored FAIL\n' >&2; bad=1
    fi
  fi
  if [ -n "$backup" ]; then
    if [ "$changed" -eq 1 ]; then
      cleanup_first=$(season_hub_lines)
      if season_extra_replace "$backup/season-extra.txt" &&
          cmp -s "$backup/season-extra.txt" "$season_extra"; then
        printf 'cleanup: data centre extra tickets restored ok\n'
      else
        printf 'cleanup: data centre extra tickets FAIL\n' >&2; bad=1
      fi
      if season_wait_hub "$cleanup_first" "$original_count" "$original_hash" "$(( $(now) + 90 ))"; then
        printf 'cleanup: hub original list installed ok\n'
      else
        printf 'cleanup: hub original list FAIL\n' >&2; bad=1
      fi
      # Restart the hub container so it forgets the path MTU it learned for the north gates.
      if $compose restart hub && wait_hub; then
        printf 'cleanup: hub restarted and /status ready ok\n'
      else
        printf 'cleanup: hub restart or /status FAIL\n' >&2; bad=1
      fi
      gate_deadline=$(( $(now) + 90 ))
      for gate in gate1 gate2 north1 north2; do
        if season_wait_gate "$gate" "$original_hash" "$gate_deadline"; then
          printf 'cleanup: %s original list installed ok\n' "$gate"
        else
          printf 'cleanup: %s original list FAIL\n' "$gate" >&2; bad=1
        fi
      done
    fi
  fi
  if [ "$bad" -ne 0 ]; then status=2; fi
  if [ -n "$backup" ]; then
    if [ "$status" -eq 0 ]; then
      if ! rm -r "$backup"; then
        printf 'cleanup: backup removal FAIL\n' >&2; status=2
      fi
    fi
    if [ "$status" -ne 0 ]; then printf 'cleanup: backup=%s\n' "$backup" >&2; fi
  fi
  if [ "$status" -ne 2 ] && [ "$judged" -eq 0 ] && [ "$mismatch_reported" -eq 0 ]; then
    printf 'environment mismatch: unexpected error\n' >&2
    status=2
  fi
  exit "$status"
}
trap cleanup 0
trap 'exit 2' HUP INT TERM

backup=$(mktemp -d lab/keys/generated/.status-stall-blackhole.XXXXXX)
cp -p "$season_extra" "$backup/season-extra.txt"
wait_hub || mismatch 'hub /status on 8081'
season_served_file "$backup/original.txt" || mismatch 'hub served ticket list'
original_count=$(wc -l < "$backup/original.txt" | tr -d ' ')
[ "$original_count" -ge 20000 ] || mismatch 'hub served list has fewer than 20000 tickets'
original_hash=$(sha256sum "$backup/original.txt" | awk '{ print $1 }')
[ "$(season_served_etag)" = "\"$original_hash\"" ] || mismatch 'hub served ETag differs from its list'
for gate in gate1 gate2 north1 north2; do
  [ "$(gate_etag "$gate")" = "\"$original_hash\"" ] || mismatch "$gate has not installed the served list"
done
run router iptables -S OUTPUT > "$backup/output.before" || mismatch 'router OUTPUT chain'
rule_position=$(awk -v rule="$rule" '/^-A OUTPUT / { position++; if ($0 == rule) { hits++; found=position } }
  END { if (hits == 1) print found }' "$backup/output.before")
[ -n "$rule_position" ] || mismatch 'router fragmentation-needed ACCEPT rule must appear exactly once'
iface=$(run router ip -o -4 addr show | awk '$4 ~ /^10\.77\.11\.2\// { print $2 }')
[ "$(printf '%s\n' "$iface" | awk 'NF { n++ } END { print n+0 }')" -eq 1 ] || mismatch 'north router interface'
original_mtu=$(run router cat "/sys/class/net/$iface/mtu") || mismatch 'north router MTU'
case $original_mtu in *[!0-9]*|'') mismatch 'north router MTU' ;; esac
hub_first=$(lines hub)
gate1_first=$(lines gate1)
gate2_first=$(lines gate2)

# Dropping only fragmentation-needed feedback makes the 1400-byte north link a black hole for full bodies.
run router iptables -D OUTPUT -p icmp -m icmp --icmp-type 3/4 -j ACCEPT || mismatch 'cannot remove fragmentation-needed rule'
rule_removed=1
mtu_changed=1
run router ip link set dev "$iface" mtu 1400 || mismatch 'cannot set north router MTU'
[ "$(run router cat "/sys/class/net/$iface/mtu")" = 1400 ] || mismatch 'north router MTU did not read back'
printf 'fault: router %s mtu=1400, fragmentation-needed not sent\n' "$iface"

# Publish three fresh signed entries through the data centre to start full north downloads.
if ! awk -F '|' '{ used[$4]=1 } END { for (n=900000000001;n<=900000000003;n++) {
  id=sprintf("GP-%012.0f",n); if (id in used) exit 1;
  printf "event7,%s,north-%d\n",id,n-900000000000
} }' "$backup/original.txt" > "$backup/new.csv"; then mismatch 'three new ticket ids collide'; fi
if ! docker run --rm -i --user "$(id -u):$(id -g)" \
  -v "$PWD/lab/keys/generated/signing-secret.hex:/signing-secret.hex:ro" \
  gatepost-venue:local sh -c 'cat > /tmp/north.csv; exec /src/build/debug/ticket_sign sign /signing-secret.hex season1 /tmp/north.csv' \
  < "$backup/new.csv" > "$backup/new.txt"; then mismatch 'three new tickets were not signed'; fi
[ "$(wc -l < "$backup/new.txt")" -eq 3 ] || mismatch 'three new tickets were not signed'
cat "$backup/original.txt" "$backup/new.txt" > "$backup/expected.txt"
new_hash=$(sha256sum "$backup/expected.txt" | awk '{ print $1 }')
new_count=$((original_count + 3))
install_first=$(lines hub)
changed=1
season_extra_append "$backup/new.txt" || mismatch 'data centre extra tickets were not published'
season_wait_hub "$install_first" "$new_count" "$new_hash" "$(( $(now) + 60 ))" || mismatch 'hub did not install data centre list'
hub_installed_us=$(logs hub | awk -v first="$install_first" -v count="tickets=$new_count" '
  NR > first && /event=season_list state=installed / && index(" " $0 " ", " " count " ") {
    split($1, field, "="); print field[2]; exit
  }')
[ -n "$hub_installed_us" ] || mismatch 'hub install time missing'
season_served_file "$backup/served.txt" || mismatch 'hub new ticket list unavailable'
[ "$(sha256sum "$backup/served.txt" | awk '{ print $1 }')" = "$new_hash" ] || mismatch 'hub served new list differs'
printf 'hub served list: %s tickets, %s bytes\n' \
  "$(wc -l < "$backup/served.txt" | tr -d ' ')" "$(wc -c < "$backup/served.txt" | tr -d ' ')"

# Each gate1 TLS status request records its start and total wait during three ticket-fetch cycles.
probe_started=1
$compose exec -T -d gate1 python3 -u -c '
import os, socket, ssl, sys, time
base = sys.argv[1]
with open(base + ".pid", "w") as pid:
    pid.write(str(os.getpid()))
ctx = ssl.create_default_context(cafile="/etc/gatepost/tls/ca.pem")
ctx.load_cert_chain("/etc/gatepost/tls/chain.pem", "/etc/gatepost/tls/key.pem")
end = time.monotonic() + 60
with open(base + ".results", "w", buffering=1) as out:
    while time.monotonic() < end:
        started = time.monotonic()
        clock = time.strftime("%H:%M:%S")
        outcome = "ok"
        deadline = started + 15
        def remaining():
            return max(0.001, deadline - time.monotonic())
        try:
            with socket.create_connection(("10.77.20.10", 8444), timeout=15) as raw:
                raw.settimeout(remaining())
                with ctx.wrap_socket(raw, server_hostname="hub.venue.lan") as tls:
                    tls.settimeout(remaining())
                    tls.sendall(b"GET /status HTTP/1.1\r\nHost: hub.venue.lan:8444\r\nConnection: close\r\n\r\n")
                    while True:
                        tls.settimeout(remaining())
                        if not tls.recv(4096):
                            break
        except (OSError, ssl.SSLError):
            outcome = "failed"
        out.write(f"{clock} {time.monotonic() - started:.3f} {outcome}\n")
        time.sleep(0.1)
with open(base + ".done", "w") as done:
    done.write("done\n")
os.unlink(base + ".pid")
' "$probe_base" || mismatch 'gate1 probe could not start'
probe_deadline=$(( $(now) + 80 ))
gate1_delay=
gate2_delay=
while :; do
  if [ -z "$gate1_delay" ] && [ "$(gate_etag gate1)" = "\"$new_hash\"" ]; then
    gate1_delay=$(( $(now) - hub_installed_us / 1000000 ))
  fi
  if [ -z "$gate2_delay" ] && [ "$(gate_etag gate2)" = "\"$new_hash\"" ]; then
    gate2_delay=$(( $(now) - hub_installed_us / 1000000 ))
  fi
  if run gate1 test -f "$probe_base.done"; then break; fi
  [ "$(now)" -lt "$probe_deadline" ] || mismatch 'gate1 probe did not finish'
  sleep 1
done
run gate1 cat "$probe_base.results" > "$backup/probes.txt" || mismatch 'gate1 probe results unavailable'
probe_count=$(wc -l < "$backup/probes.txt" | tr -d ' ')
[ "$probe_count" -gt 0 ] || mismatch 'gate1 probe returned no results'
longest=$(awk 'BEGIN { longest=0 } $2 > longest { longest=$2 } END { printf "%.2f", longest }' "$backup/probes.txt")
printf '8444 status probes: %s, longest wait: %s s\n' "$probe_count" "$longest"
awk '$2 > 1 { printf "8444 status waited %.2f s at %s\n", $2, $1 }' "$backup/probes.txt"
printf 'hub status_client lines since drill start (time= removed):\n'
logs hub | awk -v first="$hub_first" 'NR > first && /event=status_client / { sub(/^time=[0-9]+ /, ""); print; found=1 } END { if (!found) print "none" }'
# A run of ticket-fetch failures is logged once, not on every failed cycle.
for gate in gate1 gate2; do
  if [ "$gate" = gate1 ]; then first=$gate1_first; else first=$gate2_first; fi
  printf '%s ticket_fetch lines since drill start (time= removed):\n' "$gate"
  logs "$gate" | awk -v first="$first" 'NR > first && /event=ticket_fetch / { sub(/^time=[0-9]+ /, ""); print; found=1 } END { if (!found) print "none" }'
  if [ "$gate" = gate1 ]; then delay=$gate1_delay; else delay=$gate2_delay; fi
  if [ -n "$delay" ]; then
    printf '%s new list: installed %s s after hub\n' "$gate" "$delay"
  else
    printf '%s new list: not installed within 60 s\n' "$gate"
  fi
done
printf '8081 status: '
run hub curl -fsS -o /dev/null -w 'HTTP %{http_code} in %{time_total} s\n' --max-time 5 \
  -H 'Host: hub.venue.lan' http://10.77.20.10:8081/status || mismatch 'hub /status on 8081 after watch'
judged=1
if awk '$2 > 1 { found=1 } END { exit !found }' "$backup/probes.txt"; then
  printf "result: 8444 held for %s s while a north gate's download was lost; gate1 waited behind it\n" "$longest"
  exit 1
fi
printf 'result: 8444 answered within 1 s\n'
exit 0
