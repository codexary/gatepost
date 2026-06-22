#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p captures/socket-exchange
for side in gate1 hub; do
  for attempt in 1 2 3 4 5 6 7 8 9 10; do
    docker compose exec -T "$side" ss -tnp state established > "captures/socket-exchange/$side-ss.txt"
    [ "$(wc -l < "captures/socket-exchange/$side-ss.txt")" -gt 1 ] && break
    sleep 1
  done
done
docker compose exec -T gate1 sh -c 'timeout 5 tcpdump -i any -s 0 -w /tmp/socket-exchange.pcap tcp port 7000' >/dev/null 2>&1 || true
docker compose cp gate1:/tmp/socket-exchange.pcap captures/socket-exchange/connection.pcap
docker compose exec -T gate1 tcpdump -nn -tttt -r /tmp/socket-exchange.pcap > captures/socket-exchange/connection.txt 2>&1
