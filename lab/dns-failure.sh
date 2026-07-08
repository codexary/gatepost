#!/bin/sh
set -eu
cd "$(dirname "$0")"
trap 'docker compose start dns >/dev/null' EXIT
docker compose stop dns
sleep 38
docker compose logs --no-log-prefix hub | tee captures/dns/failure.txt
grep 'ALERT dc DNS unavailable; using last good' captures/dns/failure.txt
grep 'ALERT dc DNS unavailable; stale address expired' captures/dns/failure.txt
