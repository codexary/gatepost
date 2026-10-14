#!/bin/sh
# Records the TCP connection that carries one scan from gate1 to the hub.
set -eu
cd "$(dirname "$0")/.."
compose='docker compose -f lab/compose.yaml'
ticket=$(sed -n '3p' lab/keys/generated/tickets.txt)
test -n "$ticket"
out=lab/captures/socket-exchange
mkdir -p "$out"
$compose exec -T gate1 sh -c \
  'timeout 4 tcpdump -i eth0 -s 0 -w /tmp/socket-exchange-all.pcap tcp port 7000' \
  >/dev/null 2>&1 &
recorder=$!
sleep 1
$compose exec -T gate1 sh -c 'printf "%s\n" "$1" > /proc/1/fd/0' sh "$ticket"
wait "$recorder" || true
# The gate also opens a short connection every second for its STATS link check. Keep the
# connection whose gate-to-hub payload carries the ticket sent above.
port=$($compose exec -T gate1 tcpdump -nn -A -r /tmp/socket-exchange-all.pcap 2>/dev/null |
  awk -v ticket="$ticket" '
    / IP 10\.77\.10\.11\.[0-9]+ > 10\.77\.20\.10\.7000: / { n = split($3, part, "."); port = part[n]; next }
    / IP [0-9.]+ > / { port = ""; next }
    port != "" && index($0, ticket) { print port; exit }')
[ -n "$port" ] || { echo "socket-exchange: no connection carried $ticket" >&2; exit 1; }
$compose exec -T gate1 tcpdump -r /tmp/socket-exchange-all.pcap -w /tmp/socket-exchange.pcap \
  "tcp port $port" >/dev/null 2>&1
$compose cp gate1:/tmp/socket-exchange.pcap "$out/connection.pcap" >/dev/null
# Times relative to the connection's first packet compare across runs and carry no capture date.
$compose exec -T gate1 tcpdump -nn -ttttt -A -r /tmp/socket-exchange.pcap > "$out/connection.txt" 2>&1
$compose exec -T gate1 uname -srm > "$out/kernel.txt"
$compose exec -T gate1 ss -tnp > "$out/gate-ss.txt"
$compose exec -T hub ss -tnp > "$out/hub-ss.txt"
