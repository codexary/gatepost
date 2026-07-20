#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p captures/mail-alert
docker compose exec -T hub sh -c 'timeout 18 tcpdump -i any -s 0 -w /tmp/mail-alert.pcap tcp port 587' >/dev/null 2>&1 &
cap=$!
sleep 1
docker compose stop gate1
sleep 14
wait "$cap" || true
docker compose cp hub:/tmp/mail-alert.pcap captures/mail-alert/submission.pcap
docker compose exec -T hub tcpdump -A -nn -ttttt -r /tmp/mail-alert.pcap > captures/mail-alert/submission.txt 2>&1
docker compose exec -T hub curl -sS http://mail:8025/api/v1/messages > captures/mail-alert/messages.json
cat captures/mail-alert/messages.json
