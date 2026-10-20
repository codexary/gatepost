#!/bin/sh
# Compare a logged gate1 scan connection with the pre-device-TLS capture.
set -eu
export LC_ALL=C
umask 077
cd "$(dirname "$0")/.."
compose='docker compose -f lab/compose.yaml'
out=lab/captures/socket-exchange
gate_tmp=
recorder=

run() {
  $compose exec -T gate1 env LC_ALL=C "$@"
}

cleanup() {
  status=$?
  trap - 0
  trap '' HUP INT TERM
  if [ -n "$recorder" ]; then wait "$recorder" || true; fi
  if [ -n "$gate_tmp" ]; then
    run rm -rf "$gate_tmp" || status=1
  fi
  if [ "$status" -ne 0 ]; then
    printf 'socket-exchange: FAIL (setup, capture or comparison failed)\n' >&2
  fi
  exit "$status"
}
trap cleanup 0
trap 'exit 1' HUP INT TERM

# Never echo the barcode or its id, including on failure.
ticket=$(sed -n '3p' lab/keys/generated/tickets.txt)
ticket_id=$(printf '%s\n' "$ticket" | awk -F'|' '
  NF == 6 && $1 == "GP1" && $2 == "season1" && $3 == "event7" &&
  length($4) >= 1 && length($4) <= 63 && $4 ~ /^[A-Za-z0-9-]+$/ &&
  length($6) == 128 && $6 ~ /^[0-9a-f]+$/ { print $4 }')
[ -n "$ticket_id" ] || {
  printf 'socket-exchange: third signed barcode is missing or malformed\n' >&2
  exit 1
}
test -s "$out/connection.pcap"
mkdir -p "$out"
gate_tmp=$(run mktemp -d /tmp/socket-exchange.XXXXXX)
$compose cp "$out/connection.pcap" "gate1:$gate_tmp/before.pcap" >/dev/null 2>&1
run sh -s -- "$gate_tmp" <<'SH' &
set -eu
umask 077
status=0
timeout 4 tcpdump --immediate-mode -i eth0 -s 0 -U -w "$1/all.pcap" \
  'tcp port 7000 and host 10.77.10.11 and host 10.77.20.10' \
  >/dev/null 2> "$1/tcpdump.log" || status=$?
# timeout sends SIGTERM; tcpdump flushes and reports capture loss before exiting.
[ "$status" -eq 0 ] || [ "$status" -eq 124 ]
grep -Eq '^0 packets dropped by kernel$' "$1/tcpdump.log"
SH
recorder=$!
attempt=0
until run grep -q 'listening on eth0' "$gate_tmp/tcpdump.log" 2>/dev/null; do
  [ "$attempt" -lt 30 ]
  kill -0 "$recorder"
  sleep 0.1
  attempt=$((attempt + 1))
done
logs=$($compose logs --no-color --no-log-prefix hub)
first=$(printf '%s' "$logs" | awk 'END { print NR + 0 }')
run sh -c 'printf "%s\n" "$1" > /proc/1/fd/0' sh "$ticket"
wait "$recorder"
recorder=
logs=$($compose logs --no-color --no-log-prefix hub)
# Only new log lines count. At the scan, retain every open gate1 peer;
# overlapping one-second link checks make attribution ambiguous, so fail.
port=$(printf '%s\n' "$logs" | awk -v first="$first" -v ticket="ticket=$ticket_id" '
  NR <= first { next }
  $3 == "event=connection_open" && $5 ~ /^peer=10\.77\.10\.11:[0-9]+$/ {
    peer = $5
    if (peer in opened) invalid = 1
    opened[peer] = NR
  }
  $3 == "event=scan" && $4 == "gate=gate1" && $5 == ticket {
    scans++
    for (peer in opened) {
      candidates++
      chosen = peer
      pending[peer] = opened[peer]
    }
  }
  $3 == "event=connection_close" && $5 ~ /^peer=10\.77\.10\.11:[0-9]+$/ {
    peer = $5
    if (peer in pending && pending[peer] == opened[peer] && $4 == "gate=gate1")
      closed++
    delete pending[peer]
    delete opened[peer]
  }
  END {
    if (NR < first || invalid || scans != 1 || candidates != 1 || closed != 1) exit 1
    sub(/^peer=10\.77\.10\.11:/, "", chosen)
    print chosen
  }') || {
  printf 'socket-exchange: hub log does not identify exactly one closed gate1 connection bracketing this scan (missing scan, incomplete logs or overlapping link check); rerun in a fresh lab\n' >&2
  exit 1
}
run tcpdump -r "$gate_tmp/all.pcap" -w "$gate_tmp/tls-connection.pcap" \
  "tcp port 7000 and tcp port $port and host 10.77.10.11 and host 10.77.20.10" \
  >/dev/null 2>&1
$compose cp "gate1:$gate_tmp/tls-connection.pcap" "$out/tls-connection.pcap" >/dev/null 2>&1
run uname -srm > "$out/kernel.txt"
run ss -tnp > "$out/gate-ss.txt"
$compose exec -T hub ss -tnp > "$out/hub-ss.txt"

# tshark payload bytes stay in Python memory. Only marker booleans and record
# counts reach stdout; the text artifact contains TLS record metadata only.
comparison_status=0
run python3 - "$gate_tmp" "$ticket_id" <<'PY' || comparison_status=$?
import collections
from pathlib import Path
import re
import subprocess
import sys
import xml.etree.ElementTree as ET


def fields(capture, names):
    command = ["tshark", "-n", "-r", str(capture)]
    command += ["-Y", "tcp.port == 7000", "-T", "fields", "-E", "occurrence=a"]
    for name in names:
        command += ["-e", name]
    return subprocess.run(command, stdout=subprocess.PIPE,
                          stderr=subprocess.DEVNULL, check=True,
                          text=True).stdout.splitlines()


def tls_packets(capture):
    # PDML keeps each record's type beside its length, even when a packet
    # mixes plaintext and encrypted records. Separate field lists lose order.
    result = subprocess.run([
        "tshark", "-n", "-r", str(capture), "-2", "-d", "tcp.port==7000,tls",
        "-Y", "tcp.port == 7000", "-T", "pdml",
    ], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, check=True)
    return ET.fromstring(result.stdout).findall("packet")


def field_value(element, name):
    return element.find(f".//field[@name='{name}']").attrib["show"]


def tls_records(packet):
    for record in packet.findall(".//field[@name='tls.record']"):
        # TLS 1.3 encrypted records use opaque_type (23); plaintext records
        # use content_type. Read only this record's fields, in capture order.
        content_type = record.find("field[@name='tls.record.opaque_type']")
        if content_type is None:
            content_type = record.find("field[@name='tls.record.content_type']")
        length = record.find("field[@name='tls.record.length']")
        if content_type is None or length is None:
            raise ValueError("incomplete TLS record fields")
        yield int(content_type.attrib["show"]), int(length.attrib["show"])


def visible(capture, ticket_id):
    streams = collections.defaultdict(list)
    for line in fields(capture, ["tcp.stream", "ip.src", "tcp.seq", "tcp.payload"]):
        stream, source, sequence, payload = line.split("\t")
        if payload:
            streams[stream, source].append(
                (int(sequence), bytes.fromhex(payload.replace(":", ""))))
    found = [False] * 4
    for segments in streams.values():
        data = bytearray()
        end = None
        for sequence, payload in sorted(segments):
            if end is None or sequence > end:
                # Never manufacture a marker by joining across missing bytes.
                data = bytearray()
                end = sequence
            overlap = max(0, end - sequence)
            data.extend(payload[overlap:])
            end = max(end, sequence + len(payload))
            checks = (b"GTP1" in data, b"gate1" in data,
                      b"GP1|" in data or re.search(rb"GP-[0-9]{12}", data) is not None,
                      ticket_id.encode("ascii") in data)
            found = [old or new for old, new in zip(found, checks)]
    return found


def compare():
    directory, ticket_id = sys.argv[1:]
    directory = Path(directory)
    before = visible(directory / "before.pcap", ticket_id)
    after_path = directory / "tls-connection.pcap"
    after = visible(after_path, ticket_id)
    counts = {"gate1->hub": 0, "hub->gate1": 0}
    sources = {"10.77.10.11": "gate1->hub", "10.77.20.10": "hub->gate1"}
    streams = set()
    syn = set()
    payload_sources = set()
    finished = False
    first_syn = None
    last_packet = None
    with (directory / "tls-connection.txt").open("w") as output:
        output.write("time_relative direction tls_content_type tls_length\n")
        for packet in tls_packets(after_path):
            time = float(field_value(packet, "frame.time_relative"))
            source = field_value(packet, "ip.src")
            direction = sources[source]
            streams.add(field_value(packet, "tcp.stream"))
            last_packet = time if last_packet is None else max(last_packet, time)
            if field_value(packet, "tcp.flags.syn") == "1":
                syn.add(source)
                first_syn = time if first_syn is None else min(first_syn, time)
            if int(field_value(packet, "tcp.len")) > 0:
                payload_sources.add(source)
            if (field_value(packet, "tcp.flags.fin") == "1" or
                    field_value(packet, "tcp.flags.reset") == "1"):
                finished = True
            for content_type, length in tls_records(packet):
                output.write(f"{time:.9f} {direction} {content_type} {length}\n")
                if content_type == 23:
                    counts[direction] += 1
    for label, markers in (("before", before), ("after", after)):
        for name, found in zip(("GTP1", "gate1", "barcode"), markers):
            print(f"{label} {name} visible: {'yes' if found else 'no'}")
    print(f"after ticket id visible: {'yes' if after[3] else 'no'}")
    for direction, count in counts.items():
        print(f"after TLS application-data {direction}: {count}")
    if (len(streams) != 1 or len(syn) != 2 or
            len(payload_sources) != 2 or not finished):
        print("socket-exchange: FAIL (capture must contain one TCP stream, SYN and payload in both directions, and at least one FIN or RST)",
              file=sys.stderr)
        return 1
    print(f"after connection duration ms: {(last_packet - first_syn) * 1000:.1f}")
    if not all(before[:3]) or any(after) or not all(counts.values()):
        print("socket-exchange: FAIL (plaintext markers missing before, visible after, or TLS application data missing)",
              file=sys.stderr)
        return 1
    return 0


try:
    status = compare()
except Exception:
    # Do not expose decoded data through exception text or subprocess diagnostics.
    print("socket-exchange: FAIL (capture decoding failed)", file=sys.stderr)
    status = 1
sys.exit(status)
PY
$compose cp "gate1:$gate_tmp/tls-connection.txt" "$out/tls-connection.txt" >/dev/null 2>&1
exit "$comparison_status"
