#!/bin/sh
set -eu
cd "$(dirname "$0")"
trap 'docker compose start dns >/dev/null' EXIT
ready=0
for attempt in $(seq 1 30); do
  if docker compose logs --no-log-prefix hub 2>/dev/null | grep -Eq 'event=dc_dns state=(resolved|recovered)'; then
    ready=1
    break
  fi
  sleep 1
done
[ "$ready" -eq 1 ] || { echo 'hub DNS probe did not resolve before drill' >&2; exit 1; }
docker compose stop dns
sleep 38
docker compose logs --no-log-prefix hub | tee captures/dns/failure.txt
grep 'event=dc_dns state=stale' captures/dns/failure.txt
grep 'event=dc_dns state=failed reason=stale_expired' captures/dns/failure.txt
awk '/event=dc_dns state=(resolved|recovered)/ { good = 1 }
     /event=dc_dns state=failed reason=stale_expired/ { if (!good) bad = 1 }
     END { exit bad }' captures/dns/failure.txt ||
  { echo 'dns-failure: stale_expired before any resolved address' >&2; exit 1; }
