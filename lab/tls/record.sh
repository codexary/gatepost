#!/bin/sh
# Run from the host while the venue lab is up; capture only identity results.
set -eu
export LC_ALL=C
cd "$(dirname "$0")/../.."
compose='docker compose -f lab/compose.yaml'
out=lab/captures/device-tls
mkdir -p "$out"

for device in hub gate1 gate2 dc dc2; do
  if $compose exec -T "$device" sh -c '
    openssl verify -CAfile /etc/gatepost/tls/ca.pem \
      -untrusted /etc/gatepost/tls/chain.pem \
      /etc/gatepost/tls/chain.pem >/dev/null 2>&1
  '; then
    printf 'device=%s chain=OK\n' "$device"
  else
    printf 'device=%s chain=FAIL\n' "$device" >&2
    exit 1
  fi
done > "$out/chains.txt"

# s_client carries the two framed requests. Decode only the two reply frames;
# never retain a full handshake or a ticket-bearing response.
$compose exec -T gate1 python3 - <<'PY' > "$out/gate-protocol.txt"
import os
import select
import struct
import subprocess
import time

header = struct.Struct('!4sBBHII')
tls = '/etc/gatepost/tls/'
command = ['openssl', 's_client', '-quiet', '-tls1_3',
           '-connect', '10.77.20.10:7000', '-servername', 'hub.venue.lan',
           '-verify_hostname', 'hub.venue.lan', '-verify_return_error',
           '-CAfile', tls + 'ca.pem', '-cert', tls + 'chain.pem',
           '-cert_chain', tls + 'chain.pem', '-key', tls + 'key.pem']
process = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                           stderr=subprocess.DEVNULL)
deadline = time.monotonic() + 8

def read_exact(count):
    data = bytearray()
    while len(data) < count:
        remaining = deadline - time.monotonic()
        if remaining <= 0 or not select.select([process.stdout], [], [], remaining)[0]:
            raise RuntimeError('s_client reply timed out')
        part = os.read(process.stdout.fileno(), count - len(data))
        if not part:
            raise RuntimeError('s_client closed before the reply')
        data.extend(part)
    return bytes(data)

try:
    requests = (header.pack(b'GTP1', 2, 7, 0, 5, 1) + b'gate1' +
                header.pack(b'GTP1', 2, 5, 0, 0, 2))
    process.stdin.write(requests)
    process.stdin.flush()
    for number, kind, expected in ((1, 8, b'OK'), (2, 6, b'scans=')):
        magic, version, reply_kind, flags, length, received = header.unpack(read_exact(16))
        body = read_exact(length)
        if (magic, version, reply_kind, flags, received) != (b'GTP1', 2, kind, 0, number):
            raise RuntimeError('wrong GTP1 reply')
        if (body != expected if number == 1 else not body.startswith(expected)):
            raise RuntimeError('unexpected GTP1 reply')
        if number == 1:
            print('HELLO=OK')
        else:
            # CONFIG has counts only; do not print any list data.
            print(body.decode('ascii'))
finally:
    process.terminate()
    try:
        process.communicate(timeout=2)
    except subprocess.TimeoutExpired:
        process.kill()
        process.communicate(timeout=2)

# Without -cert_chain, s_client sends only the first certificate from -cert.
# Send the same requests: a completed client handshake alone does not prove acceptance.
leaf_command = command.copy()
chain_option = leaf_command.index('-cert_chain')
del leaf_command[chain_option:chain_option + 2]
leaf = subprocess.run(leaf_command, input=requests, stdout=subprocess.PIPE,
                      stderr=subprocess.PIPE, timeout=8)
if leaf.returncode == 0 or leaf.stdout or b'unknown ca' not in leaf.stderr.lower():
    raise RuntimeError('leaf-only client was not refused with unknown ca')
print('HELLO=REFUSED chain=leaf_only reason=unknown_ca')
PY
grep -q '^scans=' "$out/gate-protocol.txt"

$compose exec -T gate1 sh -c '
  result=$(curl --silent --show-error --fail --max-time 10 --noproxy "*" \
    --resolve hub.venue.lan:8444:10.77.20.10 \
    --cacert /etc/gatepost/tls/ca.pem \
    --cert /etc/gatepost/tls/chain.pem --key /etc/gatepost/tls/key.pem \
    --output /dev/null --write-out "%{http_code} %{size_download}" \
    https://hub.venue.lan:8444/tickets)
  set -- $result
  [ "$1" = 200 ] && awk -v bytes="$2" "BEGIN { exit !(bytes > 0) }"
  printf "status=%s bytes=%s\n" "$1" "$2"
' > "$out/gate-status.txt"

$compose exec -T hub sh -c '
  tmp=$(mktemp -d)
  trap "rm -rf \"\$tmp\"" EXIT HUP INT TERM
  base="https://api.elsworne.example:8443/tickets.gpb"
  first=$(curl --silent --show-error --fail --max-time 10 --noproxy "*" \
    --cacert /etc/gatepost/tls/ca.pem \
    --cert /etc/gatepost/tls/chain.pem --key /etc/gatepost/tls/key.pem \
    --dump-header "$tmp/first" --output /dev/null --write-out "%{http_code}" "$base")
  [ "$first" = 200 ]
  etag=$(awk "tolower(\$1) == \"etag:\" {gsub(/\\r/, \"\", \$2); print \$2}" "$tmp/first")
  [ -n "$etag" ]
  printf "status=%s etag=%s\n" "$first" "$etag"
  second=$(curl --silent --show-error --fail --max-time 10 --noproxy "*" \
    --cacert /etc/gatepost/tls/ca.pem \
    --cert /etc/gatepost/tls/chain.pem --key /etc/gatepost/tls/key.pem \
    -H "If-None-Match: $etag" --output /dev/null --write-out "%{http_code}" "$base")
  [ "$second" = 304 ]
  printf "conditional_status=%s\n" "$second"
' > "$out/hub-dc.txt"

$compose logs --no-color --no-log-prefix hub |
  sed -E 's/^time=[^ ]+ //' |
  grep -E 'event=dc_(sync|link) ' |
  tail -n 12 > "$out/hub-events.txt"
grep -q 'event=dc_sync ' "$out/hub-events.txt"
grep -q 'event=dc_link ' "$out/hub-events.txt"
printf 'recorded=%s\n' "$out"
