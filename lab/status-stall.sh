#!/usr/bin/env bash
# A gate loses power in the middle of a ticket download. Does the hub's HTTP listener keep answering?
# Run with the venue lab up. WATCH sets how many seconds to watch afterwards (default 30).
set -euo pipefail
umask 077
cd "$(dirname "$0")/.."
compose='docker compose -f lab/compose.yaml'
watch=${WATCH:-30}
tickets=lab/keys/generated/tickets.txt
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
    $compose exec -T gate2 sh -c 'p=$(cat /tmp/stall-port 2>/dev/null)
        if [ -n "$p" ]; then iptables -D OUTPUT -p tcp --sport "$p" -j DROP
            iptables -D INPUT -p tcp --dport "$p" -j DROP; fi
        [ -s /tmp/stall-pid ] && kill "$(cat /tmp/stall-pid)"; rm -f /tmp/stall-port /tmp/stall-pid' \
        >/dev/null 2>&1 || true
    if [ "$changed" -eq 1 ]; then
        # Preserve the inode used by the hub's read-only bind mount.
        if ! cat "$backup/tickets.txt" > "$tickets" || ! cmp "$backup/tickets.txt" "$tickets"; then
            printf 'cleanup original signed list: FAIL; backup=%s/tickets.txt\n' "$backup" >&2
            exit 1
        fi
    fi
    rm -r "$backup"
}
trap cleanup EXIT
cp -p "$tickets" "$backup/tickets.txt"
$compose exec -T hub uname -srm
# Generate a larger signed list with the same ids and seats as the normal lab list.
docker run --rm --user "$(id -u):$(id -g)" \
    -v "$PWD/lab/keys/generated/signing-secret.hex:/signing-secret.hex:ro" \
    gatepost-venue:local sh -c '
        set -eu
        umask 077
        python3 /src/tools/gen_tickets.py 200000 /tmp/unsigned.txt
        awk '\''{ printf "event7,%s,seat-%d\n", $0, NR - 1 }'\'' /tmp/unsigned.txt > /tmp/tickets.csv
        exec /src/build/debug/ticket_sign sign /signing-secret.hex season1 /tmp/tickets.csv' \
    > "$backup/large.txt"
changed=1
cat "$backup/large.txt" > "$tickets"
printf 'hub signed list: 200000 tickets\n'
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
