#!/bin/sh
set -eu
cd "$(dirname "$0")"
expected=$(docker compose exec -T dc sha256sum /src/lab/data/tickets.gpb | cut -d ' ' -f 1)
actual=$(docker compose exec -T hub sha256sum /tmp/http-sync.gpb | cut -d ' ' -f 1)
echo "expected=$expected"
echo "actual=$actual"
[ "$expected" = "$actual" ]
