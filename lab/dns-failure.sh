#!/bin/sh
set -eu
cd "$(dirname "$0")"
trap 'docker compose start dns >/dev/null' EXIT
docker compose stop dns
sleep 38
docker compose logs --no-log-prefix hub | tee captures/dns/failure.txt
grep 'event=dc_dns state=stale' captures/dns/failure.txt
grep 'event=dc_dns state=failed reason=stale_expired' captures/dns/failure.txt
