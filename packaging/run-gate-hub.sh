#!/bin/sh
set -eu
: "${CREDENTIALS_DIRECTORY:?systemd credentials are required}"
export GATEPOST_TLS_CA="$CREDENTIALS_DIRECTORY/ca.pem"
export GATEPOST_TLS_CERT="$CREDENTIALS_DIRECTORY/server-chain.crt"
export GATEPOST_TLS_KEY="$CREDENTIALS_DIRECTORY/server.key"
export GATEPOST_MAC_KEY_DIR="/etc/gatepost/mac-keys"
exec /usr/bin/gate-hub \
  "${GATEPOST_TICKETS:-/var/lib/gatepost/tickets.txt}" \
  "${GATEPOST_LISTEN_PORT:-7000}" pool
