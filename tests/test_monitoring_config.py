#!/usr/bin/env python3
"""Monitoring configuration must match the hub's live metric families."""
import json
import os
from pathlib import Path
import re
import socket
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
compose = (ROOT / 'lab/compose.yaml').read_text()
assert not re.search(r'GRAFANA|prometheus|grafana', compose, re.IGNORECASE)

monitor = (ROOT / 'lab/monitoring.yaml').read_text()
blocks = dict(re.findall(r'^  (prometheus|grafana):\n((?:^(?:    |\n).*(?:\n|$))*)',
                         monitor, re.MULTILINE))
assert set(blocks) == {'prometheus', 'grafana'}, blocks.keys()
for service, block in blocks.items():
    images = re.findall(r'^    image: (\S+)$', block, re.MULTILINE)
    assert len(images) == 1 and re.fullmatch(
        r'[a-z0-9/-]+:[A-Za-z0-9_.-]+@sha256:[0-9a-f]{64}', images[0]), (service, images)
    ports = re.findall(r'^    ports: \["([^"]+)"\]$', block, re.MULTILINE)
    assert len(ports) == 1 and re.fullmatch(r'127\.0\.0\.1:\d+:\d+', ports[0]), (service, ports)

dashboard = json.loads((ROOT / 'lab/monitoring/grafana/venue-entrance.json').read_text())
expressions = [target['expr'] for panel in dashboard['panels']
               for target in panel.get('targets', [])]
assert expressions and all('job="gate-hub"' in expr for expr in expressions)
all_expr = '\n'.join(expressions)
for required in ('status="incomplete"', 'status!~"200|206|304"',
                 'gatepost_tls_handshake_failures_total',
                 'gatepost_gate_list_status', 'gatepost_gate_list_confirmed_age_seconds'):
    assert required in all_expr, required
assert not re.search(r'gatepost_\w*(?:list_age|fetch_failures)\w*', all_expr)
names = set(re.findall(r'gatepost_[a-z0-9_]+', all_expr))
families = {re.sub(r'_(?:bucket|sum|count)$', '', name) for name in names}

with tempfile.TemporaryDirectory() as directory:
    tickets = Path(directory) / 'tickets.txt'
    tickets.write_text('GP-000000000000\n')
    with socket.socket() as reserved:
        reserved.bind(('127.0.0.1', 0))
        port = reserved.getsockname()[1]
    env = dict(os.environ, GATEPOST_STATUS='1')
    hub = subprocess.Popen([sys.argv[1], str(tickets), str(port), 'pool'], env=env,
                           stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    try:
        assert hub.stdout.readline().startswith(b'listening=')
        deadline = time.monotonic() + 5
        while True:
            try:
                with socket.create_connection(('127.0.0.1', 8081), timeout=1) as peer:
                    peer.settimeout(2)
                    peer.sendall(b'GET /metrics HTTP/1.1\r\nHost: hub.venue.lan\r\n\r\n')
                    data = bytearray()
                    while block := peer.recv(65536):
                        data.extend(block)
                break
            except OSError:
                if time.monotonic() >= deadline:
                    raise
                time.sleep(.1)
        header, body = bytes(data).split(b'\r\n\r\n', 1)
        assert header.startswith(b'HTTP/1.1 200'), header
        rendered = set(re.findall(rb'^# TYPE (gatepost_[a-z0-9_]+) ', body, re.MULTILINE))
        assert families <= {name.decode() for name in rendered}, families
    finally:
        hub.terminate()
        hub.wait(timeout=5)
