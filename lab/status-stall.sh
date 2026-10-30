#!/usr/bin/env bash
# A gate loses power in the middle of a ticket download. Does the hub's HTTP listener keep answering?
# Run with the venue lab up. WATCH sets how many seconds to watch afterwards (default 30).
set -euo pipefail
umask 077
cd "$(dirname "$0")/.."
compose='docker compose -f lab/compose.yaml'
watch=${WATCH:-30}
. lab/season-extra.sh
stall_extra=${STALL_EXTRA:-0}
[[ "$stall_extra" =~ ^[0-9]+$ ]] || { echo 'STALL_EXTRA must be a non-negative integer' >&2; exit 2; }
backup=$(mktemp -d lab/keys/generated/.status-stall.XXXXXX)
changed=0
status() {  # Fatima's check: the hub's own /status, five seconds at most
    $compose exec -T hub curl -s -o /dev/null -w 'HTTP %{http_code} in %{time_total} s' --max-time 5 \
        -H 'Host: hub.venue.lan' http://10.77.20.10:8081/status || echo ' (no reply within 5 s)'
}
tls_status() {  # Gate1 asks the held TLS listener with its own certificate.
    $compose exec -T gate1 curl -s --noproxy '*' -o /dev/null -w 'HTTP %{http_code} in %{time_total} s' --max-time 5 \
        --cacert /etc/gatepost/tls/ca.pem \
        --cert /etc/gatepost/tls/chain.pem --key /etc/gatepost/tls/key.pem \
        --connect-to hub.venue.lan:8444:10.77.20.10:8444 \
        https://hub.venue.lan:8444/status || echo ' (no reply within 5 s)'
}
cleanup() {
    result=$?
    trap - EXIT
    $compose exec -T gate2 sh -c 'p=$(cat /tmp/stall-port 2>/dev/null)
        if [ -n "$p" ]; then iptables -D OUTPUT -p tcp --sport "$p" -j DROP
            iptables -D INPUT -p tcp --dport "$p" -j DROP; fi
        [ -s /tmp/stall-pid ] && kill "$(cat /tmp/stall-pid)"; rm -f /tmp/stall-port /tmp/stall-pid' \
        >/dev/null 2>&1 || true
    if [ "$changed" -eq 1 ]; then
        cleanup_first=$(season_hub_lines)
        if ! season_extra_replace "$backup/season-extra.txt" ||
            ! cmp "$backup/season-extra.txt" "$season_extra"; then
            printf 'cleanup data centre extra tickets: FAIL; backup=%s/season-extra.txt\n' "$backup" >&2
            result=1
        elif ! season_wait_hub "$cleanup_first" "$original_count" "$original_hash" "$(( $(date +%s) + 90 ))"; then
            printf 'cleanup hub original list: FAIL\n' >&2
            result=1
        else
            for gate in gate1 gate2; do
                if ! season_wait_gate "$gate" "$original_hash" "$(( $(date +%s) + 90 ))"; then
                    result=1
                fi
            done
        fi
    fi
    if [ "$result" -eq 0 ]; then rm -r "$backup"; fi
    exit "$result"
}
trap cleanup EXIT
cp -p "$season_extra" "$backup/season-extra.txt"
$compose exec -T hub uname -srm
season_served_file "$backup/original.txt"
original_count=$(wc -l < "$backup/original.txt" | tr -d ' ')
original_hash=$(sha256sum "$backup/original.txt" | awk '{ print $1 }')
if [ "$stall_extra" -gt 0 ]; then
    python3 - "$stall_extra" > "$backup/extra.csv" <<'PY'
import sys
for number in range(20000, 20000 + int(sys.argv[1])):
    print(f'event7,GP-{number:012d},stall-{number}')
PY
    if ! python3 - "$backup/original.txt" "$backup/extra.csv" <<'PY'
import sys
present = {line.split('|')[3] for line in open(sys.argv[1]) if line.startswith('GP1|')}
sys.exit(0 if all(row.split(',')[1] not in present for row in open(sys.argv[2])) else 1)
PY
    then
        echo 'STALL_EXTRA ticket id collides with the served list' >&2
        exit 2
    fi
    docker run --rm -i --user "$(id -u):$(id -g)" \
        -v "$PWD/lab/keys/generated/signing-secret.hex:/signing-secret.hex:ro" \
        gatepost-venue:local sh -c '
            set -eu
            umask 077
            cat > /tmp/stall.csv
            exec /src/build/debug/ticket_sign sign /signing-secret.hex season1 /tmp/stall.csv' \
        < "$backup/extra.csv" > "$backup/extra.txt"
    [ "$(wc -l < "$backup/extra.txt")" -eq "$stall_extra" ]
    hub_first=$(season_hub_lines)
    changed=1
    season_extra_append "$backup/extra.txt"
    cat "$backup/original.txt" "$backup/extra.txt" > "$backup/expected.txt"
    expected_hash=$(sha256sum "$backup/expected.txt" | awk '{ print $1 }')
    expected_count=$((original_count + stall_extra))
    season_wait_hub "$hub_first" "$expected_count" "$expected_hash" "$(( $(date +%s) + 90 ))"
    for gate in gate1 gate2; do
        season_wait_gate "$gate" "$expected_hash" "$(( $(date +%s) + 90 ))"
    done
fi
season_served_file "$backup/served.txt"
served_hash=$(sha256sum "$backup/served.txt" | awk '{ print $1 }')
[ "$(season_served_etag)" = "\"$served_hash\"" ]
printf 'hub served list: %s tickets, %s bytes\n' \
    "$(wc -l < "$backup/served.txt" | tr -d ' ')" "$(wc -c < "$backup/served.txt" | tr -d ' ')"
echo "status before (8081): $(status)"
echo "status before (8444): $(tls_status)"
since=$(date -u +%Y-%m-%dT%H:%M:%SZ)
# gate2 starts a download with a 64 KiB receive buffer, reads one block, then stops reading.
$compose exec -T -d gate2 python3 -c "
import os, socket, ssl, time
open('/tmp/stall-pid', 'w').write(str(os.getpid()))
s = socket.socket(); s.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 65536)
s.connect(('10.77.20.10', 8444))
context = ssl.create_default_context(cafile='/etc/gatepost/tls/ca.pem')
context.load_cert_chain('/etc/gatepost/tls/chain.pem', '/etc/gatepost/tls/key.pem')
s = context.wrap_socket(s, server_hostname='hub.venue.lan')
s.sendall(b'GET /tickets HTTP/1.1\r\nHost: hub.venue.lan:8444\r\n\r\n'); s.recv(65536)
open('/tmp/stall-port', 'w').write(str(s.getsockname()[1])); time.sleep(3600)"
for _ in $(seq 1 50); do port=$($compose exec -T gate2 cat /tmp/stall-port 2>/dev/null || :); [ -n "$port" ] && break; sleep .1; done
[ -n "$port" ]
# Power loss: from now on gate2 sends nothing on that connection and takes nothing in.
$compose exec -T gate2 iptables -I OUTPUT -p tcp --sport "$port" -j DROP
$compose exec -T gate2 iptables -I INPUT -p tcp --dport "$port" -j DROP
echo "gate2 download from port $port cut at $(date -u +%H:%M:%S)"
started=$(date +%s)
while [ $(( $(date +%s) - started )) -lt "$watch" ]; do
    echo "after $(( $(date +%s) - started )) s: 8081 status $(status)"
    echo "after $(( $(date +%s) - started )) s: 8444 status $(tls_status)"
    sleep 5
done
echo '## hub send queue towards gate2 (ss -tn on the hub)'
$compose exec -T hub ss -tn state established '( sport = :8444 )' || true
echo '## gate1 ticket_fetch log lines since the drill started (time= removed)'
$compose logs --no-log-prefix --since "$since" gate1 2>/dev/null | grep -a 'event=ticket_fetch' | sed 's/^time=[0-9]* //' || echo 'none'
echo '## hub status_client log lines since the drill started (time= removed)'
$compose logs --no-log-prefix --since "$since" hub 2>/dev/null | grep -a 'event=status_client' | sed 's/^time=[0-9]* //' || echo 'none'
