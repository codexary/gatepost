#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
compose='docker compose -f lab/compose.yaml'
out=lab/captures/venue-network
stage=readiness
tmp=

run() {
  service=$1
  shift
  $compose exec -T "$service" env LC_ALL=C "$@" 2>/dev/null
}

cleanup() {
  status=$?
  trap - 0
  if [ -n "$tmp" ]; then
    run gate1 sh -c '
      if [ -f "$1/pid" ]; then kill -INT "$(cat "$1/pid")" 2>/dev/null || true; fi
      rm -rf "$1"
    ' sh "$tmp" >/dev/null || true
  fi
  if [ "$status" -ne 0 ]; then printf '%s: FAIL\n' "$stage" >&2; fi
  exit "$status"
}
trap cleanup 0
trap 'exit 1' HUP INT TERM

ok() {
  printf '%s: ok\n' "$stage"
}

capture() {
  if ! run gate1 sh -s -- "$tmp" "$1" <<'SH'
set -eu
tmp=$1
kind=$2
pid=
cleanup() {
  if [ -n "$pid" ]; then kill -INT "$pid" 2>/dev/null || true; wait "$pid" || true; fi
  rm -f "$tmp/pid"
}
trap cleanup 0
trap 'exit 1' HUP INT TERM
filter=icmp
case "$kind" in
  arp) expected='Reply 10.77.10.2 is-at ' ;;
  ttl) expected='IP 10.77.10.2 > 10.77.10.11: ICMP time exceeded in-transit' ;;
  udp) expected='IP 10.77.20.10 > 10.77.10.11: ICMP 10.77.20.10 udp port 7999 unreachable' ;;
esac
if [ "$kind" = arp ]; then
  ip neigh flush to 10.77.10.2 dev eth0
  # Only the gate and its gateway, so other ARP on the segment stays out of the capture.
  filter='arp and host 10.77.10.2 and host 10.77.10.11'
fi
timeout -s INT 10 tcpdump -i eth0 -s 0 -U -w "$tmp/packets.pcap" \
  "$filter" 2> "$tmp/tcpdump.log" &
pid=$!
printf '%s\n' "$pid" > "$tmp/pid"
# Wait for the socket to be listening before generating the packet under test.
attempt=0
until grep -q 'listening on eth0' "$tmp/tcpdump.log"; do
  kill -0 "$pid"
  [ "$attempt" -lt 5 ]
  sleep 1
  attempt=$((attempt + 1))
done
case "$kind" in
  arp) ping -c 1 -W 2 10.77.10.2 > "$tmp/ping.txt" ;;
  ttl)
    result=0
    ping -c 1 -W 2 -t 1 10.77.20.10 > "$tmp/ping.txt" || result=$?
    [ "$result" -le 1 ]
    ;;
  udp)
    python3 - > "$tmp/port-unreachable.txt" <<'PY'
import socket

with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
    sock.settimeout(3)
    sock.connect(("10.77.20.10", 7999))
    sock.send(b"venue-network")
    try:
        sock.recv(1024)
    except ConnectionRefusedError:
        print("ConnectionRefusedError")
    else:
        raise SystemExit("unexpected UDP reply")
PY
    ;;
esac
# The gate sees its own ARP broadcast twice, so a packet count cannot identify the reply.
# Packets that passed the filter may not have reached tcpdump yet when it is stopped.
attempt=0
until tcpdump -nn -r "$tmp/packets.pcap" 2>/dev/null | grep -Fq "$expected"; do
  [ "$attempt" -lt 50 ]
  kill -0 "$pid"
  sleep 0.2
  attempt=$((attempt + 1))
done
result=0
kill -INT "$pid" 2>/dev/null || result=$?
wait "$pid" || result=$?
pid=
rm -f "$tmp/pid"
[ "$result" -eq 0 ]
if [ "$kind" = arp ]; then
  tcpdump -nn -e -ttttt -r "$tmp/packets.pcap"
  ip neigh show 10.77.10.2 dev eth0
  cat "$tmp/ping.txt"
else
  tcpdump -nn -ttttt -r "$tmp/packets.pcap"
fi
SH
  then
    run gate1 cat "$tmp/tcpdump.log" >&2
    return 1
  fi
}

ready_start=$(date +%s)
while :; do
  ready=1
  for gate in gate1 gate2; do
    remaining=$((30 - $(date +%s) + ready_start))
    [ "$remaining" -gt 0 ]
    case "$gate" in gate1) address=10.77.10.11/24 ;; gate2) address=10.77.10.12/24 ;; esac
    if ! run "$gate" timeout "$remaining" sh -c '
      ip -o -4 addr show dev eth0 | grep -Fq " inet $1 " &&
        [ "$(readlink /proc/1/exe)" = /src/build/debug/gated ]
    ' sh "$address"; then ready=0; fi
  done
  [ "$(($(date +%s) - ready_start))" -lt 30 ]
  [ "$ready" -eq 0 ] || break
  sleep 1
done
mkdir -p "$out"

stage=kernel.txt
run hub uname -srm > "$out/$stage"
awk 'NF == 3 && $1 == "Linux" { found = 1 } END { exit !found }' "$out/$stage"
ok

stage=firewall.txt
run router iptables -S FORWARD > "$out/$stage"
grep -Fxq -- '-A FORWARD -s 10.77.40.0/27 -d 10.77.0.0/16 -j DROP' "$out/$stage"
ok

stage=dhcp.txt
: > "$out/$stage"
for gate in gate1 gate2; do
  logs=$($compose logs --no-log-prefix "$gate" 2>/dev/null)
  printf '%s\n' "$logs" | awk -v gate="$gate" '
    /DHCPDISCOVER|DHCPOFFER|DHCPREQUEST|DHCPACK|bound to/ { print gate ": " $0 }
  ' >> "$out/$stage"
  case "$gate" in gate1) address=10.77.10.11 ;; gate2) address=10.77.10.12 ;; esac
  awk -v gate="$gate:" -v address="$address" '
    $1 == gate && $2 == "DHCPACK" && $3 == "of" && $4 == address &&
      $5 == "from" && $6 == "10.77.10.53" { ack = 1 }
    $1 == gate && $2 == "bound" && $3 == "to" && $4 == address && ack { bound = 1 }
    END { exit !bound }
  ' "$out/$stage"
done
ok

stage=arp-gateway.txt
gate_mac=$(run gate1 cat /sys/class/net/eth0/address)
addresses=$(run router ip -o -4 addr show)
router_dev=$(printf '%s\n' "$addresses" | awk '
  $4 == "10.77.10.2/24" { sub(/@.*/, "", $2); print $2; exit }')
[ -n "$router_dev" ]
router_mac=$(run router cat "/sys/class/net/$router_dev/address")
[ -n "$gate_mac" ] && [ -n "$router_mac" ]
tmp=$(run gate1 mktemp -d /tmp/venue-network.XXXXXX)
[ -n "$tmp" ]
capture arp > "$out/$stage"
awk -v gate="$gate_mac" -v router="$router_mac" '
  $2 == gate && $3 == ">" && $4 == "ff:ff:ff:ff:ff:ff," &&
    /Request who-has 10\.77\.10\.2 tell 10\.77\.10\.11([ ,]|$)/ { request = 1 }
  $2 == router && index($0, "Reply 10.77.10.2 is-at " router) { reply = 1 }
  $1 == "10.77.10.2" {
    for (i = 2; i < NF; i++) if ($i == "lladdr" && $(i + 1) == router) neighbour = 1
  }
  /bytes from 10\.77\.10\.2:.* ttl=64([[:space:]]|$)/ { ping = 1 }
  END { exit !(request && reply && neighbour && ping) }
' "$out/$stage"
ok

stage=traceroute.txt
run gate1 traceroute -n -m 4 -q 1 10.77.20.10 > "$out/$stage"
awk '
  $1 == "1" && $2 == "10.77.10.2" { router = 1 }
  $1 == "2" && $2 == "10.77.20.10" { hub = 1 }
  END { exit !(router && hub) }
' "$out/$stage"
ok

stage=ttl.txt
capture ttl > "$out/$stage"
grep -Eq 'IP 10\.77\.10\.11 > 10\.77\.20\.10: ICMP echo request,' "$out/$stage"
grep -Fq 'IP 10.77.10.2 > 10.77.10.11: ICMP time exceeded in-transit' "$out/$stage"
ok

stage=port-unreachable.txt
listeners=$(run hub ss -lun)
printf '%s\n' "$listeners" | awk '$4 ~ /:7999$/ { found = 1 } END { exit found }'
capture udp > "$out/icmp.txt"
run gate1 cat "$tmp/port-unreachable.txt" > "$out/$stage"
[ "$(tail -n 1 "$out/$stage")" = ConnectionRefusedError ]
ok

stage=icmp.txt
grep -Fq 'IP 10.77.20.10 > 10.77.10.11: ICMP 10.77.20.10 udp port 7999 unreachable' "$out/$stage"
ok

stage=guest.txt
# The guest phone reaches its own gateway; the router drops what it sends to any venue network.
run guest-phone ping -c 1 -W 2 10.77.40.2 > "$out/$stage"
grep -Eq 'bytes from 10\.77\.40\.2:.* ttl=64([[:space:]]|$)' "$out/$stage"
grep -Eq '^1 packets transmitted, 1 received,' "$out/$stage"
# Packets counted by the router's guest rule, so the missing replies can be traced to that rule.
dropped() {
  run router iptables -L FORWARD -v -n -x |
    awk '$3 == "DROP" && $8 == "10.77.40.0/27" && $9 == "10.77.0.0/16" { print $1 }'
}
before=$(dropped)
[ -n "$before" ]
for target in 10.77.20.10 10.77.10.11; do
  result=0
  blocked=$(run guest-phone ping -c 2 -W 1 "$target") || result=$?
  printf '\n%s\n' "$blocked" >> "$out/$stage"
  [ "$result" -eq 1 ]
  printf '%s\n' "$blocked" | grep -Eq '^2 packets transmitted, 0 received,'
done
after=$(dropped)
printf '\nrouter guest rule: %s packets dropped during these pings\n' "$((after - before))" >> "$out/$stage"
[ "$((after - before))" -eq 4 ]
ok
