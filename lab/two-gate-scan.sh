#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
compose='docker compose -f lab/compose.yaml'
trap '$compose down -v; rm -rf lab/runtime' EXIT
$compose up -d --build
waited=0
until [ "$($compose exec -T gate1 readlink /proc/1/exe)" = /src/build/debug/gated ] &&
      [ "$($compose exec -T gate2 readlink /proc/1/exe)" = /src/build/debug/gated ]; do
    if [ "$waited" -ge 10 ]; then
        printf 'Gates did not start gated within 10 seconds\n' >&2
        exit 1
    fi
    sleep 1
    waited=$((waited + 1))
done
$compose exec -T gate1 sh -c "printf 'GP-000000000010\n' > /proc/1/fd/0"
$compose exec -T gate2 sh -c "printf 'GP-000000000010\nGP-000000000011\n' > /proc/1/fd/0"
sleep 2
first=$($compose logs --no-log-prefix gate1 | grep -c '^ACCEPT$')
second=$($compose logs --no-log-prefix gate2 | grep -E '^(ACCEPT|REJECT)$' | tr '\n' ' ')
if [ "$first" -lt 1 ] || [ "$second" != 'REJECT ACCEPT ' ]; then
    printf 'gate1 ACCEPT lines: %s; gate2 decisions in order: %s\n' "$first" "$second" >&2
    exit 1
fi
printf 'gate1 ACCEPT; gate2 REJECT then ACCEPT\n'
