#!/bin/sh
set -eu
: "${CREDENTIALS_DIRECTORY:?systemd credentials are required}"
export GATEPOST_TLS_CA="$CREDENTIALS_DIRECTORY/ca.pem"
export GATEPOST_TLS_CERT="$CREDENTIALS_DIRECTORY/client-chain.crt"
export GATEPOST_TLS_KEY="$CREDENTIALS_DIRECTORY/client.key"
export GATEPOST_MAC_KEY_DIR="/etc/gatepost/mac-keys"
exec /usr/bin/gated \
  --scanner "${GATEPOST_SCANNER:-tty:/dev/ttyACM0}" \
  --outputs "${GATEPOST_OUTPUTS:-gpio:/dev/gpiochip0}" \
  --gate-id "${GATEPOST_GATE_ID:-gate-1}" \
  --arp-interface "${GATEPOST_ARP_INTERFACE:-eth0}" \
  --hub "${GATEPOST_HUB:?hub address is required}" \
  "${GATEPOST_TICKETS:-/var/lib/gatepost/tickets.txt}"
