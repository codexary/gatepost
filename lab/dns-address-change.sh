#!/bin/sh
set -eu
cd "$(dirname "$0")"
printf '10.77.30.11 api.elsworne.example\n' > dc.hosts
docker compose kill -s HUP dns
docker compose exec -T hub dig @10.77.20.53 api.elsworne.example +short
docker compose stop dc
