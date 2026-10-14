#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
compose='docker compose -f lab/compose.yaml'
ticket=$(sed -n '11p' lab/keys/generated/tickets.txt)
test -n "$ticket"
mkdir -p lab/captures/offline-reports
{
  $compose exec -T hub uname -srm
  $compose stop hub
  $compose exec -T gate1 sh -c 'printf "%s\n" "$1" > /proc/1/fd/0' sh "$ticket"
  $compose exec -T gate2 sh -c 'printf "%s\n" "$1" > /proc/1/fd/0' sh "$ticket"
  sleep 2
  $compose logs --no-log-prefix gate1 | grep '^ACCEPT$'
  $compose logs --no-log-prefix gate2 | grep '^ACCEPT$'
  $compose start hub
  found=0
  for attempt in 1 2 3 4 5 6 7 8 9 10; do
    body=$($compose exec -T hub curl -fsS -H "Host: hub.venue.lan" --max-time 2 http://10.77.20.10:8081/status || true)
    case "$body" in *'"offline_duplicates":1'*) found=1; break;; esac
    sleep 1
  done
  [ "$found" -eq 1 ]
  printf '%s\n' "$body"
  $compose exec -T hub sh -c 'wc -l /var/lib/gatepost/reports.log'
} | tee lab/captures/offline-reports/session.txt
