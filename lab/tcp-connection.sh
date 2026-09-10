#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
compose='docker compose -f lab/compose.yaml'
mkdir -p lab/captures/tcp-network
{
    $compose exec -T hub uname -srm
    $compose exec -T hub python3 /src/lab/tcp-restart.py
} | tee lab/captures/tcp-network/restart.txt
iface=$($compose exec -T router sh -c "ip -o -4 addr show | awk '\$4 ~ /^10\\.77\\.20\\.2\\// {print \$2}'")
[ -n "$iface" ]
trap '$compose exec -T router tc qdisc del dev "$iface" root 2>/dev/null || true' EXIT
$compose exec -T router tc qdisc add dev "$iface" root tbf rate 20mbit burst 32kb latency 400ms
{
    $compose exec -T dc uname -srm
    $compose exec -T dc cat /proc/sys/net/ipv4/tcp_available_congestion_control
    $compose exec -T router tc qdisc show dev "$iface"
    $compose exec -T hub sh -c \
        'curl -f --max-time 90 -s -o /dev/null \
         -w "HTTP %{http_code} bytes=%{size_download} seconds=%{time_total}\n" \
         http://10.77.30.10:8080/tickets.gpb' &
    download=$!
    for sample in 1 2 3 4 5 6; do
        sleep 1
        printf 'sample=%s\n' "$sample"
        $compose exec -T dc ss -ti state established '( sport = :8080 )' || true
    done
    wait "$download"
} | tee lab/captures/tcp-network/cwnd.txt
