#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p captures/mail-alert
before=$(mktemp)
trap 'rm -f "$before"' EXIT
docker compose exec -T hub curl -sS http://10.77.20.25:8025/api/v1/messages > "$before"
# The hub has an address on more than one network: capture on the one that reaches the mail service.
iface=$(docker compose exec -T hub ip route get 10.77.20.25 |
    awk '/ dev / { for (i=1; i<=NF; i++) if ($i=="dev") { print $(i+1); exit } }')
[ -n "$iface" ]
docker compose exec -T hub sh -c \
    "timeout 18 tcpdump -i $iface -s 0 -w /tmp/mail-alert.pcap tcp port 587" >/dev/null 2>&1 &
cap=$!
sleep 2
docker compose stop gate1
sleep 14
wait "$cap" || true
docker compose cp hub:/tmp/mail-alert.pcap captures/mail-alert/submission.pcap
docker compose exec -T hub tcpdump -A -nn -ttttt -r /tmp/mail-alert.pcap > captures/mail-alert/submission.txt 2>&1
docker compose exec -T hub curl -sS http://10.77.20.25:8025/api/v1/messages > captures/mail-alert/messages.json
docker compose exec -T hub uname -srm > captures/mail-alert/kernel.txt
docker compose logs --no-log-prefix hub > captures/mail-alert/hub.log
grep 'event=mail_alert gate=gate1 state=sent' captures/mail-alert/hub.log
[ "$(docker compose exec -T hub tcpdump -nn -r /tmp/mail-alert.pcap 2>/dev/null | wc -l)" -gt 0 ]
python3 - "$before" <<'PYTEST'
import json, sys
with open(sys.argv[1]) as source:
    seen = {message['ID'] for message in json.load(source)['messages']}
with open('captures/mail-alert/messages.json') as source:
    messages = [m for m in json.load(source)['messages'] if m['ID'] not in seen]
assert len(messages) == 1, messages
assert messages[0]['Subject'] == 'Gate gate1 offline', messages[0]
print('Mailpit: one Gate gate1 offline alert')
PYTEST
