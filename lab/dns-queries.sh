#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p captures/dns
{
  echo '$ dig hub.venue.lan'
  docker compose exec -T hub dig hub.venue.lan +noall +answer
  echo '$ dig @10.77.20.53 api.elsworne.example'
  docker compose exec -T hub dig @10.77.20.53 api.elsworne.example +noall +answer
  echo '$ dig @10.77.20.53 example.org'
  docker compose exec -T hub dig @10.77.20.53 example.org +noall +answer
  echo '$ dnsmasq forwarding log'
  docker compose logs --tail=12 dns
} | tee captures/dns/queries.txt
