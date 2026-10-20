#!/usr/bin/env python3
"""HTTP status and ticket distribution against the C hub and gate."""
import os
import hashlib
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import threading
import time
from urllib import request, error

GATED, HUB = sys.argv[1:]

def free_port():
    with socket.socket() as peer:
        peer.bind(('127.0.0.1', 0))
        return peer.getsockname()[1]

def raw_http(data):
    with socket.create_connection(('127.0.0.1', 8081), timeout=2) as peer:
        peer.sendall(data)
        response = bytearray()
        while block := peer.recv(4096):
            response.extend(block)
    return bytes(response)

with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    source = root / 'hub.txt'
    source.write_text('GP-000000000001\nGP-000000000002\n')
    gate_file = root / 'gate.txt'
    gate_file.write_text('GP-999999999999\n')
    port = free_port()
    environment = os.environ.copy()
    environment['GATEPOST_STATUS'] = '1'
    hub = subprocess.Popen([HUB, str(source), str(port), 'pool'], env=environment,
                           stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    try:
        for _ in range(100):
            try:
                with socket.create_connection(('127.0.0.1', 8081), timeout=.1):
                    break
            except OSError:
                time.sleep(.02)
        else:
            raise AssertionError('HTTP listener did not start')
        wrong = raw_http(b'GET /status HTTP/1.1\r\nHost: wrong.example\r\n\r\n')
        assert wrong.startswith(b'HTTP/1.1 400'), wrong[:120]
        good = raw_http(b'GET /status HTTP/1.1\r\nHost: hub.venue.lan\r\n\r\n')
        assert good.startswith(b'HTTP/1.1 200'), good[:120]
        # A gate started with --hub <address> asks with that address as Host; the default list has names.
        by_address = raw_http(b'GET /tickets HTTP/1.1\r\nHost: 10.77.20.10:8081\r\n\r\n')
        assert by_address.startswith(b'HTTP/1.1 400'), by_address[:120]
        full = raw_http(b'GET /tickets HTTP/1.1\r\nHost: hub.venue.lan\r\n\r\n')
        head, body = full.split(b'\r\n\r\n', 1)
        assert body == source.read_bytes()
        etag = next(line.split(b': ', 1)[1] for line in head.split(b'\r\n') if line.startswith(b'ETag:'))
        digest = next(line.split(b': ', 1)[1] for line in head.split(b'\r\n')
                      if line.startswith(b'X-Content-SHA256:'))
        assert digest.decode() == hashlib.sha256(body).hexdigest()
        conditional = raw_http(b'GET /tickets HTTP/1.1\r\nHost: hub.venue.lan\r\nIf-None-Match: ' + etag + b'\r\n\r\n')
        assert conditional.startswith(b'HTTP/1.1 304'), conditional[:120]
        partial = raw_http(b'GET /tickets HTTP/1.1\r\nHost: hub.venue.lan\r\nRange: bytes=3-\r\n\r\n')
        partial_head, partial_body = partial.split(b'\r\n\r\n', 1)
        assert partial_head.startswith(b'HTTP/1.1 206') and partial_body == body[3:]
        assert b'Content-Range: bytes 3-' in partial_head
        gate = subprocess.run([GATED, '--hub', f'127.0.0.1:{port}', str(gate_file)],
                              input='GP-000000000001\n', text=True, capture_output=True,
                              timeout=5)
        assert gate.returncode == 0 and gate.stdout == 'ACCEPT\n', gate
        assert gate_file.read_bytes() == body
        assert (root / 'gate.txt.etag').read_text().strip().encode() == etag
        # A crash between the list and metadata renames can leave this pair.
        gate_file.write_bytes(b'GP-999999999999\n')
        recovered = subprocess.run([GATED, '--hub', f'127.0.0.1:{port}', str(gate_file)],
                                   input='', text=True, capture_output=True, timeout=5)
        assert recovered.returncode == 0 and gate_file.read_bytes() == body, recovered
        assert 'event=ticket_etag state=dropped reason=list_mismatch' in recovered.stderr
        for line, expected in ((b'STATS probe\n', b'scans='),
                               (b'SCAN probe GP-000000000002\n', b'ACCEPT\n'),
                               (b'SCAN probe GP-000000000002\n', b'REJECT\n'),
                               (b'SCAN probe GP-999999999999\n', b'REJECT\n'),
                               (b'SCAN probe \n', b'')):
            with socket.create_connection(('127.0.0.1', port), timeout=2) as peer:
                peer.sendall(line)
                assert peer.recv(128).startswith(expected)
        metrics = raw_http(b'GET /metrics HTTP/1.1\r\nHost: hub.venue.lan\r\n\r\n')
        metrics_head, metrics_body = metrics.split(b'\r\n\r\n', 1)
        assert b'text/plain; version=0.0.4' in metrics_head
        expected_lines = (
            b'# TYPE gatepost_scans_total counter',
            b'gatepost_scans_total{gate="gate-1",result="accept"} 1',
            b'gatepost_scans_total{gate="probe",result="accept"} 1',
            b'gatepost_scans_total{gate="probe",result="reject_used"} 1',
            b'gatepost_scans_total{gate="probe",result="reject_unknown"} 1',
            b'gatepost_scans_total{gate="probe",result="error"} 1',
            b'# TYPE gatepost_decision_seconds histogram',
            b'gatepost_decision_seconds_count{gate="probe"} 4',
            b'gatepost_connected_gates{gate="probe"} 0',
            b'gatepost_last_stats_age_seconds{gate="probe"}',
            b'# TYPE gatepost_ticket_list_info gauge',
            b'# TYPE gatepost_ticket_list_age_seconds gauge',
            b'# TYPE gatepost_dc_sync_attempts_total counter',
            b'# TYPE gatepost_worker_queue_depth gauge',
            b'gatepost_http_requests_total{route="health",status="200"} 1',
            b'gatepost_http_requests_total{route="tickets",status="200"} ',
            b'gatepost_http_requests_total{route="tickets",status="206"} 1',
            b'gatepost_http_requests_total{route="tickets",status="304"} 1',
        )
        for expected in expected_lines:
            assert expected in metrics_body, expected
        assert metrics_body.count(b'# HELP ') >= 8
    finally:
        hub.terminate()
        hub.wait(timeout=3)

    # With the address in GATEPOST_STATUS_HOSTS the same Host is accepted, and a Host left out is refused.
    listed_hosts = dict(environment, GATEPOST_STATUS_HOSTS='hub.venue.lan,10.77.20.10:8081')
    refusing_port = free_port()
    hub = subprocess.Popen([HUB, str(source), str(refusing_port), 'pool'], env=listed_hosts,
                           stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    try:
        for _ in range(100):
            try:
                with socket.create_connection(('127.0.0.1', 8081), timeout=.1):
                    break
            except OSError:
                time.sleep(.02)
        else:
            raise AssertionError('HTTP listener did not start with a Host list')
        listed = raw_http(b'GET /status HTTP/1.1\r\nHost: 10.77.20.10:8081\r\n\r\n')
        assert listed.startswith(b'HTTP/1.1 200'), listed[:120]
        # This gate asks with Host 127.0.0.1:8081, outside the list: it keeps its list and logs once.
        kept = b'GP-999999999999\n'
        gate_file.write_bytes(kept)
        (root / 'gate.txt.etag').unlink(missing_ok=True)
        refused = subprocess.run([GATED, '--hub', f'127.0.0.1:{refusing_port}', str(gate_file)],
                                 input='', text=True, capture_output=True, timeout=5)
        assert refused.returncode == 0 and gate_file.read_bytes() == kept, refused
        assert refused.stderr.count('event=ticket_fetch state=failed http=400 curl=0 '
                                    'reason=http') == 1, refused
    finally:
        hub.terminate()
        hub.wait(timeout=3)

    class TicketReply(BaseHTTPRequestHandler):
        def do_GET(self):
            payload = b'GP-000000000001\nGP-000000000002\n'
            digest = hashlib.sha256(payload).hexdigest()
            self.send_response(200)
            self.send_header('ETag', f'"{digest}"')
            self.send_header('X-Content-SHA256', digest)
            self.send_header('Content-Length', str(len(payload)))
            self.end_headers()
            self.wfile.write(payload if not self.server.corrupt else payload[:-1] + b'X')

        def log_message(self, *_):
            pass

    with HTTPServer(('127.0.0.1', 0), TicketReply) as server:
        thread = threading.Thread(target=server.serve_forever, daemon=True)
        thread.start()
        try:
            for corrupt, fault in ((True, None), (False, 'GATEPOST_TEST_META_WRITE_FAIL'),
                                   (False, 'GATEPOST_TEST_META_RENAME_FAIL')):
                old = b'GP-999999999999\n'
                gate_file.write_bytes(old)
                meta_file = root / 'gate.txt.etag'
                old_etag = '"' + hashlib.sha256(old).hexdigest() + '"\n'
                meta_file.write_text(old_etag)
                server.corrupt = corrupt
                environment = dict(os.environ,
                                   GATEPOST_TICKETS_URL=f'http://127.0.0.1:{server.server_port}/tickets',
                                   GATEPOST_OFFLINE_FILE=str(root / f"offline-{fault or corrupt}.log"))
                if fault:
                    environment[fault] = '1'
                gate = subprocess.run([GATED, '--hub', f'127.0.0.1:{free_port()}',
                                       str(gate_file)], input='GP-999999999999\n', text=True,
                                      capture_output=True, timeout=5, env=environment)
                assert gate.returncode == 0 and gate.stdout == 'ACCEPT\n', gate
                assert gate_file.read_bytes() == old
                assert meta_file.read_text() == old_etag
        finally:
            server.shutdown()
            thread.join()
