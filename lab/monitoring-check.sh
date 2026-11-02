#!/bin/sh
# Check a running venue lab without stopping its existing services.
set -u
cd "$(dirname "$0")/.." || exit 2

monitor_started=0
result='environment mismatch'
code=2
compose_monitor() {
  docker compose -f lab/compose.yaml -f lab/monitoring.yaml "$@"
}
finish() {
  if [ "$monitor_started" -eq 1 ]; then
    compose_monitor rm -sfv prometheus grafana >/dev/null 2>&1 || {
      result='failed (monitoring cleanup)'
      code=1
    }
  fi
  printf 'result: %s\n' "$result"
  exit "$code"
}
trap finish 0
trap 'result=failed; code=1; exit 1' 1 2 3 15
fail() {
  result='failed'
  code=1
  printf '%s\n' "$1" >&2
  exit 1
}
mismatch() {
  printf '%s\n' "$1" >&2
  exit 2
}

for tool in docker python3 openssl; do
  command -v "$tool" >/dev/null 2>&1 || mismatch "missing $tool"
done
monitor_running=$(GATEPOST_GRAFANA_ADMIN_PASSWORD="${GATEPOST_GRAFANA_ADMIN_PASSWORD:-unused-for-ps}" \
  compose_monitor ps --status running --services 2>/dev/null) ||
  mismatch 'monitoring status is unavailable'
if printf '%s\n' "$monitor_running" | grep -Eq '^(prometheus|grafana)$'; then
  mismatch 'monitoring is already running; stop it with docker compose -f lab/compose.yaml -f lab/monitoring.yaml rm -sfv prometheus grafana, then run the check again'
fi
running=$(docker compose -f lab/compose.yaml ps --status running --services 2>/dev/null) ||
  mismatch 'venue lab is unavailable'
for service in hub gate1 gate2; do
  printf '%s\n' "$running" | grep -qx "$service" || mismatch "venue $service is not running"
done
# Wait for all monitored gates to install their ticket lists.
for attempt in $(seq 1 90); do
  ready=1
  for gate in gate1 gate2 north1 north2; do
    docker compose -f lab/compose.yaml exec -T "$gate" test -f /var/lib/gatepost/tickets.txt.etag 2>/dev/null || ready=0
  done
  [ "$ready" -eq 0 ] || break
  sleep 1
done
[ "$ready" -eq 1 ] || fail 'a monitored gate has not installed its ticket list'

if [ -z "${GATEPOST_GRAFANA_ADMIN_PASSWORD:-}" ]; then
  GATEPOST_GRAFANA_ADMIN_PASSWORD=$(openssl rand -hex 24) || mismatch 'cannot generate password'
  printf '%s\n' 'Generated a temporary Grafana administrator password for this check.'
fi
export GATEPOST_GRAFANA_ADMIN_PASSWORD
monitor_started=1
compose_monitor up -d --wait prometheus grafana >/dev/null || fail 'monitoring services did not start'

python3 - <<'PY' || fail 'Prometheus did not report gate-hub up'
import json
import time
import urllib.request

url = 'http://127.0.0.1:28090/api/v1/targets'
deadline = time.monotonic() + 90
while time.monotonic() < deadline:
    try:
        with urllib.request.urlopen(url, timeout=3) as response:
            targets = json.load(response)['data']['activeTargets']
        if any(t['labels'].get('job') == 'gate-hub' and t['health'] == 'up'
               for t in targets):
            break
    except (OSError, KeyError, ValueError):
        pass
    time.sleep(2)
else:
    raise SystemExit(1)
PY

# Spread distinct scans over several five-second scrapes for rate panels.
for line in 11 12 13 14; do
  compose_monitor exec -T gate1 sh -c 'sed -n "${1}p" /tickets/tickets.txt > /proc/1/fd/0' sh "$line" >/dev/null ||
    fail 'could not send gate1 scan'
  compose_monitor exec -T gate2 sh -c 'sed -n "${1}p" /tickets/tickets.txt > /proc/1/fd/0' sh "$line" >/dev/null ||
    fail 'could not send gate2 scan'
  sleep 6
done

python3 - <<'PY' || fail 'dashboard queries or Grafana provisioning failed'
import json
import os
from pathlib import Path
import time
import urllib.parse
import urllib.request

dashboard = json.loads(Path('lab/monitoring/grafana/venue-entrance.json').read_text())
queries = [(p['title'], t['expr']) for p in dashboard['panels']
           for t in p.get('targets', [])]
assert queries
assert all('job="gate-hub"' in query for _, query in queries)
base = 'http://127.0.0.1:28090/api/v1/query?'
deadline = time.monotonic() + 75
pending = []
while time.monotonic() < deadline:
    pending = []
    for title, query in queries:
        try:
            url = base + urllib.parse.urlencode({'query': query})
            with urllib.request.urlopen(url, timeout=5) as response:
                answer = json.load(response)
            series = answer['data']['result']
            if answer['status'] != 'success' or not series:
                pending.append(title)
        except (OSError, KeyError, ValueError):
            pending.append(title)
    try:
        scan_url = base + urllib.parse.urlencode(
            {'query': 'gatepost_scans_total{job="gate-hub"}'})
        with urllib.request.urlopen(scan_url, timeout=5) as response:
            scans = json.load(response)['data']['result']
        if not any(float(item['value'][1]) > 0 for item in scans):
            pending.append('scan counters')
    except (OSError, KeyError, ValueError):
        pending.append('scan counters')
    if not pending:
        break
    time.sleep(2)
else:
    raise SystemExit('queries with no series: ' + ', '.join(pending))

credentials = ('admin:' + os.environ['GATEPOST_GRAFANA_ADMIN_PASSWORD']).encode()
import base64
headers = {'Authorization': 'Basic ' + base64.b64encode(credentials).decode()}
for path, check in (
        ('/api/datasources/uid/venue-prometheus',
         lambda data: data['uid'] == 'venue-prometheus' and
         data['url'] == 'http://10.77.20.50:9090'),
        ('/api/dashboards/uid/venue-entrance',
         lambda data: data['dashboard']['title'] == 'Venue entrance')):
    request = urllib.request.Request('http://127.0.0.1:28080' + path, headers=headers)
    with urllib.request.urlopen(request, timeout=8) as response:
        assert check(json.load(response)), path
PY
result='ok'
code=0
