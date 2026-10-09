#!/bin/sh
set -eu
export LC_ALL=C
rm -f /run/bgp-edge-ready
addresses=$(ip -o -4 addr show)
mobile_if=$(printf '%s\n' "$addresses" | awk '
  $4 == "192.0.2.10/29" { sub(/@.*/, "", $2); dev = $2; count++ }
  END { if (count != 1) exit 1; print dev }')
# The /32 belongs to the mobile operator, routed over the separate lab access link.
ip address replace 192.0.2.130/32 dev "$mobile_if"
defaults=$(ip -4 route show default)
if [ -n "$defaults" ]; then ip route flush default; fi
ip route add default via 192.0.2.3 metric 100
ip route add default via 192.0.2.11 metric 400
iptables -P FORWARD ACCEPT
iptables -t nat -A POSTROUTING -s 198.51.100.0/29 -o "$mobile_if" \
  -j SNAT --to-source 192.0.2.130
touch /run/bgp-edge-ready
exec sleep infinity
