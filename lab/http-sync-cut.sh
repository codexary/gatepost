#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p captures/http-sync
docker compose exec -T hub rm -f /tmp/http-sync.gpb /tmp/http-sync.gpb.part /tmp/http-sync.gpb.etag
docker compose exec -T hub sh -c 'GATEPOST_HTTP_VERBOSE=1 /src/build/debug/hub-sync http://api.elsworne.example:8080/tickets.gpb /tmp/http-sync.gpb' > captures/http-sync/sync.txt 2>&1 &
transfer=$!
sleep 1
docker compose exec -T router tc qdisc add dev eth0 root netem loss 100%
sleep 9
docker compose exec -T router tc qdisc del dev eth0 root || true
wait "$transfer" || true
docker compose exec -T dc sha256sum /src/lab/data/tickets.gpb
docker compose exec -T hub sha256sum /tmp/http-sync.gpb
