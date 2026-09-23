#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
compose='docker compose -f lab/compose.yaml'
mkdir -p lab/captures/udp-reliability
trap '$compose exec -T gate1 tc qdisc del dev eth0 root 2>/dev/null || true' EXIT
{
  $compose exec -T gate1 uname -srm
  for loss in 0 5 20; do
    $compose exec -T gate1 tc qdisc del dev eth0 root 2>/dev/null || true
    $compose exec -T gate1 tc qdisc add dev eth0 root netem delay 20ms loss "$loss%"
    for window in 1 8; do
      printf 'loss=%s%% ' "$loss"
      $compose exec -T gate1 /src/build/debug/udp_scan client 10.77.20.10 100 "$window" gate1
    done
  done
} | tee lab/captures/udp-reliability/netem.txt
