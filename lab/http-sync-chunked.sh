#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p captures/http-sync
docker compose exec -T hub uname -srm > captures/http-sync/kernel.txt
docker compose exec -T hub rm -f /tmp/http-sync-chunked.gpb \
    /tmp/http-sync-chunked.gpb.part /tmp/http-sync-chunked.gpb.etag
docker compose exec -T hub sh -c \
    'GATEPOST_HTTP_VERBOSE=1 /src/build/debug/hub-sync \
     https://api.elsworne.example:8443/tickets-chunked.gpb /tmp/http-sync-chunked.gpb' \
    > captures/http-sync/chunked.txt 2>&1
expected=$(docker compose exec -T dc sha256sum /src/lab/data/tickets.gpb | cut -d ' ' -f 1)
actual=$(docker compose exec -T hub sha256sum /tmp/http-sync-chunked.gpb | cut -d ' ' -f 1)
echo "expected=$expected"
echo "actual=$actual"
[ "$expected" = "$actual" ]
