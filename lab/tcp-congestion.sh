#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
compose='docker compose -f lab/compose.yaml'
mkdir -p lab/captures/tcp-network
iface=$($compose exec -T router sh -c "ip -o -4 addr show | awk '\$4 ~ /^10\\.77\\.20\\.2\\// {print \$2}'")
[ -n "$iface" ]
trap '$compose exec -T router tc qdisc del dev "$iface" root 2>/dev/null || true' EXIT
$compose exec -T router tc qdisc add dev "$iface" root tbf rate 20mbit burst 32kb latency 400ms
output=lab/captures/tcp-network/congestion.txt
{
  $compose exec -T dc uname -srm
  printf '%s\n' '$ cat /proc/sys/net/ipv4/tcp_available_congestion_control'
  $compose exec -T dc cat /proc/sys/net/ipv4/tcp_available_congestion_control
  $compose exec -T router tc qdisc show dev "$iface"
  for algorithm in reno cubic; do
    printf 'algorithm=%s started_utc=%s\n' "$algorithm" "$(date -u +%Y-%m-%dT%H:%M:%SZ)"
    printf '$ docker compose -f lab/compose.yaml exec -T dc python3 /src/lab/tcp-download-server.py %s 8082\n' \
      "$algorithm"
    $compose exec -T dc python3 /src/lab/tcp-download-server.py "$algorithm" 8082 &
    server=$!
    sleep 1
    printf '%s\n' \
      '$ docker compose -f lab/compose.yaml exec -T hub curl -f --max-time 90 -s -o /dev/null \' \
      '  -w "HTTP %{http_code} bytes=%{size_download} seconds=%{time_total}\n" \' \
      '  http://10.77.30.10:8082/' 
    $compose exec -T hub curl -f --max-time 90 -s -o /dev/null \
      -w 'HTTP %{http_code} bytes=%{size_download} seconds=%{time_total}\n' \
      http://10.77.30.10:8082/ &
    download=$!
    for sample in 1 2 3 4 5 6; do
      sleep 1
      printf 'algorithm=%s sample=%s time_utc=%s\n' "$algorithm" "$sample" "$(date -u +%Y-%m-%dT%H:%M:%SZ)"
      $compose exec -T dc ss -ti state established '( sport = :8082 )' || true
    done
    wait "$download"
    wait "$server"
    printf 'algorithm=%s completed_utc=%s\n' "$algorithm" "$(date -u +%Y-%m-%dT%H:%M:%SZ)"
  done
} | tee "$output"
