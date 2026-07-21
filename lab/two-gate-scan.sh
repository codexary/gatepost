#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
compose='docker compose -f lab/compose.yaml'
trap '$compose down -v; rm -rf lab/runtime' EXIT
$compose up -d --build
sleep 2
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
