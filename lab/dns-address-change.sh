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
for attempt in $(seq 1 15); do
  if docker compose logs --no-log-prefix hub 2>/dev/null |
      grep -q 'event=dc_link state=connected address=10.77.30.11 previous=10.77.30.10'; then
    echo 'hub moved to 10.77.30.11'
    exit 0
  fi
  sleep 1
done
echo 'dns-address-change: hub did not log the move to 10.77.30.11' >&2
exit 1
