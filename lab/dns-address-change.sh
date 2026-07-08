#!/bin/sh
set -eu
cd "$(dirname "$0")"
cp dc.hosts /tmp/gatepost-dc-hosts-original
restore() {
    cp /tmp/gatepost-dc-hosts-original dc.hosts
    docker compose start dc >/dev/null
    docker compose kill -s HUP dns >/dev/null
}
trap restore EXIT
printf '10.77.30.11 api.elsworne.example\n' > dc.hosts
docker compose kill -s HUP dns
docker compose exec -T hub dig @10.77.20.53 api.elsworne.example +short
docker compose stop dc
