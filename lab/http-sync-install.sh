#!/bin/sh
set -eu
cd "$(dirname "$0")"
# Waits until both gates hold the list the hub serves on /tickets: each gate's ETag must equal the hub's.
served() {
  docker compose exec -T gate1 curl -sS --noproxy '*' -o /dev/null -D - \
      --cacert /etc/gatepost/tls/ca.pem \
      --cert /etc/gatepost/tls/chain.pem --key /etc/gatepost/tls/key.pem \
      --connect-to hub.venue.lan:8444:10.77.20.10:8444 \
      https://hub.venue.lan:8444/tickets 2>/dev/null | tr -d '\r' | sed -n 's/^ETag: //p'
}
etag() { docker compose exec -T "$1" cat /var/lib/gatepost/tickets.txt.etag 2>/dev/null || :; }
for attempt in $(seq 1 90); do
  hub=$(served)
  gate1=$(etag gate1)
  gate2=$(etag gate2)
  if [ -n "$hub" ] && [ "$gate1" = "$hub" ] && [ "$gate2" = "$hub" ]; then
    break
  fi
  sleep 2
done
echo "hub etag=${hub:-none}"
echo "gate1 etag=${gate1:-none}"
echo "gate2 etag=${gate2:-none}"
if [ -z "$hub" ] || [ "$gate1" != "$hub" ] || [ "$gate2" != "$hub" ]; then
  echo 'http-sync-install: a gate did not install the hub list' >&2
  exit 1
fi
