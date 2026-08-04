#!/bin/sh
set -eu
cd "$(dirname "$0")"
docker compose exec -T hub curl -fsS -H 'Host: hub.venue.lan' \
    http://10.77.20.10:8081/metrics > /tmp/gatepost-metrics.txt
grep '^# TYPE gatepost_scans_total counter$' /tmp/gatepost-metrics.txt
grep '^# TYPE gatepost_decision_seconds histogram$' /tmp/gatepost-metrics.txt
grep '^gatepost_worker_queue_depth ' /tmp/gatepost-metrics.txt
status=$(docker compose exec -T gate1 curl -sS -o /dev/null -w '%{http_code}' \
    -H 'Host: hub.venue.lan' http://10.77.20.10:8081/metrics)
[ "$status" = 403 ]
echo "gate metrics status=$status"
