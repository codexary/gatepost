#!/usr/bin/env bash
# A gate loses power in the middle of a ticket download. Does the hub's HTTP listener keep answering?
# Run with the venue lab up. WATCH sets how many seconds to watch afterwards (default 30).
set -euo pipefail
cd "$(dirname "$0")/.."
compose='docker compose -f lab/compose.yaml'
watch=${WATCH:-30}
status() {  # Fatima's check: the hub's own /status, five seconds at most
    $compose exec -T hub curl -s -o /dev/null -w 'HTTP %{http_code} in %{time_total} s' --max-time 5 \
        -H 'Host: hub.venue.lan' http://10.77.20.10:8081/status || echo ' (no reply within 5 s)'
}
cleanup() {
    $compose exec -T gate2 sh -c 'p=$(cat /tmp/stall-port 2>/dev/null)
        if [ -n "$p" ]; then iptables -D OUTPUT -p tcp --sport "$p" -j DROP
            iptables -D INPUT -p tcp --dport "$p" -j DROP; fi
        [ -s /tmp/stall-pid ] && kill "$(cat /tmp/stall-pid)"; rm -f /tmp/stall-port /tmp/stall-pid' \
        >/dev/null 2>&1 || true
    $compose exec -T hub python3 /src/tools/gen_tickets.py 100 /src/lab/tickets.txt
}
trap cleanup EXIT
$compose exec -T hub uname -srm
echo '$ docker compose -f lab/compose.yaml exec -T hub python3 /src/tools/gen_tickets.py 200000 /src/lab/tickets.txt'
$compose exec -T hub python3 /src/tools/gen_tickets.py 200000 /src/lab/tickets.txt
echo "status before: $(status)"
since=$(date -u +%Y-%m-%dT%H:%M:%SZ)
# gate2 starts a download with a 64 KiB receive buffer, reads one block, then stops reading.
$compose exec -T -d gate2 python3 -c "
import os, socket, time
open('/tmp/stall-pid', 'w').write(str(os.getpid()))
s = socket.socket(); s.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 65536)
s.connect(('10.77.20.10', 8081))
s.sendall(b'GET /tickets HTTP/1.1\r\nHost: hub.venue.lan\r\n\r\n'); s.recv(65536)
open('/tmp/stall-port', 'w').write(str(s.getsockname()[1])); time.sleep(3600)"
for _ in $(seq 1 50); do port=$($compose exec -T gate2 cat /tmp/stall-port 2>/dev/null || :); [ -n "$port" ] && break; sleep .1; done
[ -n "$port" ]
# Power loss: from now on gate2 sends nothing on that connection and takes nothing in.
$compose exec -T gate2 iptables -I OUTPUT -p tcp --sport "$port" -j DROP
$compose exec -T gate2 iptables -I INPUT -p tcp --dport "$port" -j DROP
echo "gate2 download from port $port cut at $(date -u +%H:%M:%S)"
started=$(date +%s)
while [ $(( $(date +%s) - started )) -lt "$watch" ]; do
    echo "after $(( $(date +%s) - started )) s: status $(status)"
    sleep 5
done
echo '## hub send queue towards gate2 (ss -tn on the hub)'
$compose exec -T hub ss -tn state established '( sport = :8081 )' || true
echo '## gate1 ticket_fetch log lines since the drill started (time= removed)'
$compose logs --no-log-prefix --since "$since" gate1 2>/dev/null | grep -a 'event=ticket_fetch' | sed 's/^time=[0-9]* //' || echo 'none'
echo '## hub status_client log lines since the drill started (time= removed)'
$compose logs --no-log-prefix --since "$since" hub 2>/dev/null | grep -a 'event=status_client' | sed 's/^time=[0-9]* //' || echo 'none'
