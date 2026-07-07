#!/bin/sh
set -eu
cd "$(dirname "$0")"
trap 'docker compose start dns >/dev/null' EXIT
docker compose stop dns
sleep 36
docker compose logs --tail=40 hub
