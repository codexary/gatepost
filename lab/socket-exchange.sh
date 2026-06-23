#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
compose='docker compose -f lab/compose.yaml'
mkdir -p lab/captures/socket-exchange
$compose exec -T gate1 sh -c \
  'timeout 4 tcpdump -i eth0 -s 0 -w /tmp/socket-exchange-all.pcap tcp port 7000' \
  >/dev/null 2>&1 &
recorder=$!
sleep 1
$compose exec -T gate1 sh -c "printf 'GP-000000000002\n' > /proc/1/fd/0"
wait "$recorder" || true
$compose cp gate1:/tmp/socket-exchange-all.pcap /tmp/gatepost-socket-exchange-all.pcap >/dev/null
$compose exec -T gate1 uname -srm > lab/captures/socket-exchange/kernel.txt
tcpdump -nn -r /tmp/gatepost-socket-exchange-all.pcap > /tmp/gatepost-socket-exchange-all.txt 2>/dev/null
port=$(sed -n \
  's/.*10\.77\.10\.11\.\([0-9][0-9]*\) > 10\.77\.20\.10\.7000: Flags \[S\].*/\1/p' \
  /tmp/gatepost-socket-exchange-all.txt | head -1)
[ -n "$port" ]
tcpdump -r /tmp/gatepost-socket-exchange-all.pcap \
  -w lab/captures/socket-exchange/connection.pcap "tcp port $port" >/dev/null 2>&1
tcpdump -nn -tttt -A -r lab/captures/socket-exchange/connection.pcap > lab/captures/socket-exchange/connection.txt 2>&1
$compose exec -T gate1 ss -tnp > lab/captures/socket-exchange/gate-ss.txt
$compose exec -T hub ss -tnp > lab/captures/socket-exchange/hub-ss.txt
