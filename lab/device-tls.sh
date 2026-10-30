#!/bin/sh
set -eu
export LC_ALL=C
umask 077
cd "$(dirname "$0")/.."
compose='docker compose -f lab/compose.yaml'
stage=readiness
failed=0
completed=0
staff_tmp=
gate_tmp=
recorder=

run() {
  service=$1
  shift
  $compose exec -T "$service" env LC_ALL=C "$@"
}

stop_capture() {
  [ -n "$recorder" ] || return 0
  run gate1 sh -c 'touch "$1/stop"' sh "$gate_tmp" || return 1
  capture_status=0
  wait "$recorder" || capture_status=$?
  recorder=
  return "$capture_status"
}

cleanup() {
  status=$?
  trap - 0
  trap '' HUP INT TERM
  if [ "$completed" -eq 0 ]; then
    printf '%s: FAIL (setup or command failed)\n' "$stage" >&2
    failed=$((failed + 1))
  fi
  if ! stop_capture; then
    printf 'cleanup capture: FAIL\n' >&2
    failed=$((failed + 1))
  fi
  for service in staff-laptop gate1; do
    case "$service" in staff-laptop) tmp=$staff_tmp ;; gate1) tmp=$gate_tmp ;; esac
    if [ -n "$tmp" ] && ! run "$service" rm -rf "$tmp"; then
      printf 'cleanup %s temporary files: FAIL\n' "$service" >&2
      failed=$((failed + 1))
    fi
  done
  printf 'result: %s checks failed\n' "$failed"
  if [ "$failed" -ne 0 ]; then status=1; fi
  exit "$status"
}
trap cleanup 0
trap 'exit 1' HUP INT TERM

report() {
  if [ "$1" -eq 1 ]; then
    printf '%s: ok\n' "$stage"
  else
    printf '%s: FAIL\n' "$stage"
    failed=$((failed + 1))
  fi
}

read_logs() {
  logs=$($compose logs --no-color --no-log-prefix hub)
}

# Line 90 of the 100-ticket list is away from socket-exchange (3), two-gate
# and offline-reports (11/12), ticket-trust's first unused ticket (1 in a fresh
# lab), and address-conflict's default scans starting at 21. A custom long
# HOLD can reach it: each drill must run in a fresh lab, without other scans.
# This ticket stays used after cleanup; do not restore admission state.
ticket=$(sed -n '90p' lab/keys/generated/tickets.txt)
ticket_id=$(printf '%s\n' "$ticket" | awk -F'|' '
  NF == 6 && $1 == "GP1" && $2 == "season1" && $3 == "event7" &&
  length($4) >= 1 && length($4) <= 63 && $4 ~ /^[A-Za-z0-9-]+$/ &&
  length($6) == 128 && $6 ~ /^[0-9a-f]+$/ { print $4 }')
test -n "$ticket_id"
dc_etag=$(run hub curl -fsS --noproxy '*' --max-time 30 \
  -H 'Range: bytes=0-' -o /dev/null -D - \
  --cacert /etc/gatepost/tls/ca.pem \
  --cert /etc/gatepost/tls/chain.pem --key /etc/gatepost/tls/key.pem \
  https://api.elsworne.example:8443/season.txt |
  tr -d '\r' | awk 'tolower($1) == "etag:" { print $2; exit }')
test -n "$dc_etag"
original_hash=$(run gate1 sh -c '
  curl -fsS --noproxy "*" --max-time 30 \
    --cacert /etc/gatepost/tls/ca.pem \
    --cert /etc/gatepost/tls/chain.pem --key /etc/gatepost/tls/key.pem \
    --connect-to hub.venue.lan:8444:10.77.20.10:8444 \
    https://hub.venue.lan:8444/tickets | sha256sum' | awk '{ print $1 }')
[ "$dc_etag" = "\"$original_hash\"" ] || {
  printf 'readiness: hub /tickets SHA-256 differs from data centre /season.txt ETag\n' >&2
  exit 1
}
run gate1 sh -c '[ "$(readlink /proc/1/exe)" = /src/build/debug/gated ]'
staff_tmp=$(run staff-laptop mktemp -d /tmp/device-tls.XXXXXX)
gate_tmp=$(run gate1 mktemp -d /tmp/device-tls.XXXXXX)
printf 'readiness: ok\n'

stage='1: the staff laptop cannot read the ticket list on either listener'
# 0 bytes on 8444 alone would also pass if nothing listened there: the hub must log the refusal.
staff_ip=$(run staff-laptop ip -4 -o addr show dev eth0 | awk '{ split($4, a, "/"); print a[1]; exit }')
test -n "$staff_ip"
read_logs
first=$(printf '%s\n' "$logs" | awk 'END { print NR + 0 }')
http_result=$(run staff-laptop sh -s -- "$staff_tmp" "$original_hash" <<'SH'
set -eu
umask 077
command -v curl >/dev/null
plain_body=$1/plain-body
tls_body=$1/tls-body
: > "$plain_body"
: > "$tls_body"
curl_status=0
http_status=$(curl --silent --noproxy '*' --connect-timeout 3 --max-time 10 \
  -H 'Host: hub.venue.lan' -o "$plain_body" -w '%{http_code}' \
  http://10.77.20.10:8081/tickets) || curl_status=$?
printf 'plaintext HTTP status: %s\n' "$http_status"
printf 'plaintext curl exit status: %s\n' "$curl_status"
actual=$(sha256sum "$plain_body")
if [ "${actual%% *}" = "$2" ]; then
  printf 'plaintext list returned: yes\n'
else
  printf 'plaintext list returned: no\n'
fi
tls_status=0
curl --silent --noproxy '*' --insecure --connect-timeout 3 --max-time 10 \
  --connect-to hub.venue.lan:8444:10.77.20.10:8444 \
  -o "$tls_body" https://hub.venue.lan:8444/tickets || tls_status=$?
printf 'TLS curl exit status: %s\n' "$tls_status"
printf 'TLS bytes received: %s\n' "$(wc -c < "$tls_body" | tr -d ' ')"
SH
)
printf '%s\n' "$http_result"
refused=no
attempt=0
while [ "$attempt" -lt 30 ]; do
  read_logs
  if printf '%s\n' "$logs" | awk -v first="$first" -v peer="peer=$staff_ip" '
    NR > first && $3 == "event=status_client" && $4 == "state=handshake_failed" &&
    $5 == "reason=no_certificate" && $6 == peer { found = 1 }
    END { exit !found }'; then refused=yes; break; fi
  sleep 0.1
  attempt=$((attempt + 1))
done
printf 'hub logged handshake_failed for the staff laptop (%s): %s\n' "$staff_ip" "$refused"
check_ok=1
if ! printf '%s\n' "$http_result" | grep -Fxq 'plaintext HTTP status: 404' ||
   ! printf '%s\n' "$http_result" | grep -Fxq 'plaintext curl exit status: 0' ||
   ! printf '%s\n' "$http_result" | grep -Fxq 'plaintext list returned: no' ||
   ! printf '%s\n' "$http_result" | grep -Fxq 'TLS bytes received: 0' ||
   [ "$refused" != yes ]; then check_ok=0; fi
report "$check_ok"

stage='2: a capture of the gate port does not show the gate id or the ticket id'
# Capture on gate1 eth0, as venue-network.sh does. Never decode payloads to stdout.
run gate1 sh -s -- "$gate_tmp" <<'SH' &
set -eu
umask 077
tmp=$1
pid=
cleanup() {
  status=$?
  trap - 0
  trap '' HUP INT TERM
  if [ -n "$pid" ]; then
    kill -INT "$pid" 2>/dev/null || true
    wait "$pid" || status=1
  fi
  exit "$status"
}
trap cleanup 0
trap 'exit 1' HUP INT TERM
tcpdump --immediate-mode -i eth0 -s 0 -U -w "$tmp/packets.pcap" \
  'tcp port 7000 and host 10.77.10.11 and host 10.77.20.10' \
  > /dev/null 2> "$tmp/tcpdump.log" &
pid=$!
deadline=$(($(date +%s) + 30))
until [ -f "$tmp/stop" ]; do
  kill -0 "$pid"
  [ "$(date +%s)" -lt "$deadline" ]
  sleep 0.1
done
SH
recorder=$!
attempt=0
# The log may not exist yet on the first polls.
until run gate1 grep -q 'listening on eth0' "$gate_tmp/tcpdump.log" 2>/dev/null; do
  [ "$attempt" -lt 50 ]
  kill -0 "$recorder"
  sleep 0.1
  attempt=$((attempt + 1))
done

# tshark ships in the venue image. Extract TCP payload bytes and sequence
# numbers, not its text/ASCII rendering, so packet boundaries cannot hide ids.
run gate1 sh -s -- "$gate_tmp" <<'SH'
set -eu
cat > "$1/inspect.py" <<'PY'
import collections
import subprocess
import sys

capture, ticket_id = sys.argv[1:]
result = subprocess.run([
    "tshark", "-n", "-r", capture, "-Y", "tcp.port == 7000",
    "-T", "fields", "-e", "tcp.stream", "-e", "ip.src",
    "-e", "tcp.seq", "-e", "tcp.payload", "-e", "tcp.flags.fin",
    "-e", "tcp.flags.reset",
], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, check=True, text=True)
streams = collections.defaultdict(list)
finished = set()
packets = 0
for line in result.stdout.splitlines():
    stream, source, sequence, payload, fin, reset = line.split("\t")
    packets += 1
    if payload:
        streams[stream, source].append((int(sequence), bytes.fromhex(payload.replace(":", ""))))
    if fin == "1" or reset == "1":
        finished.add(stream)

visible = [False, False]
needles = [b"gate1", ticket_id.encode("ascii")]
for segments in streams.values():
    data = bytearray()
    end = None
    for sequence, payload in sorted(segments):
        if end is None or sequence > end:
            # Do not join bytes across a missing segment.
            data = bytearray()
            end = sequence
        overlap = max(0, end - sequence)
        data.extend(payload[overlap:])
        end = max(end, sequence + len(payload))
        for i, needle in enumerate(needles):
            visible[i] |= needle in data

# Empty captures and one-way traffic are not evidence of protected scans.
# Require payload both ways and a FIN or RST in that stream: the gate can
# reset the hub's close_notify after closing its own socket.
complete = any(all((stream, source) in streams
                   for source in ("10.77.10.11", "10.77.20.10"))
               for stream in finished)
print(packets, int(complete), *("yes" if found else "no" for found in visible))
# hub.venue.lan is a public TLS server name; deliberately do not search for it.
PY
SH

read_logs
first=$(printf '%s\n' "$logs" | awk 'END { print NR + 0 }')
started=$(run gate1 date +%s)
run gate1 sh -c 'printf "%s\n" "$1" > /proc/1/fd/0' sh "$ticket"
while :; do
  read_logs
  accepted=0
  if printf '%s\n' "$logs" | awk -v first="$first" -v field="ticket=$ticket_id" '
    NR > first && $3 == "event=scan" && $4 == "gate=gate1" &&
    $5 == field && $6 == "result=ACCEPT" { found = 1 }
    END { exit !found }'; then accepted=1; fi
  # A live pcap can end partway through the next record; retry that snapshot.
  observed=$(run gate1 python3 "$gate_tmp/inspect.py" "$gate_tmp/packets.pcap" "$ticket_id" 2>/dev/null) ||
    observed='0 0 no no'
  set -- $observed
  elapsed=$(($(run gate1 date +%s) - started))
  [ "$elapsed" -le 15 ]
  if [ "$accepted" -eq 1 ] && [ "$2" -eq 1 ]; then break; fi
  kill -0 "$recorder"
  sleep 0.1
done
printf 'hub: scan accepted after=%ss\n' "$elapsed"
stop_capture
# Reject capture loss rather than treating missing bytes as confidentiality.
run gate1 grep -Eq '^0 packets dropped by kernel$' "$gate_tmp/tcpdump.log"
observed=$(run gate1 python3 "$gate_tmp/inspect.py" "$gate_tmp/packets.pcap" "$ticket_id")
set -- $observed
[ "$1" -gt 0 ] && [ "$2" -eq 1 ]
printf 'gate id visible: %s\n' "$3"
printf 'ticket id visible: %s\n' "$4"
printf 'captured packets to 7000 (both directions): %s\n' "$1"
check_ok=0
if [ "$3" = no ] && [ "$4" = no ]; then check_ok=1; fi
report "$check_ok"
completed=1
