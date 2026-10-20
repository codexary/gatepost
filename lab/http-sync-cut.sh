#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p captures/http-sync
docker compose exec -T hub uname -srm > captures/http-sync/kernel.txt
docker compose exec -T hub rm -f /tmp/http-sync.gpb /tmp/http-sync.gpb.part /tmp/http-sync.gpb.etag
docker compose exec -T hub sh -c \
    'GATEPOST_HTTP_VERBOSE=1 /src/build/debug/hub-sync \
     https://api.elsworne.example:8443/tickets.gpb /tmp/http-sync.gpb' \
    > captures/http-sync/sync.txt 2>&1 &
transfer=$!
sleep 1
iface=$(docker compose exec -T router ip route get 10.77.20.10 |
    awk '/ dev / { for (i=1; i<=NF; i++) if ($i=="dev") { print $(i+1); exit } }')
[ -n "$iface" ]
trap 'docker compose exec -T router tc qdisc del dev "$iface" root 2>/dev/null || true' EXIT
docker compose exec -T router tc qdisc add dev "$iface" root netem loss 100%
sleep 9
docker compose exec -T router tc qdisc del dev "$iface" root
trap - EXIT
wait "$transfer" || true
docker compose exec -T dc sha256sum /src/lab/data/tickets.gpb
docker compose exec -T hub sha256sum /tmp/http-sync.gpb
