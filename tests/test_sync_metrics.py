#!/usr/bin/env python3
"""A completed data-centre synchronization is visible on the status listener."""
from hashlib import sha256
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import os
from pathlib import Path
import re
import socket
import subprocess
import sys
import tempfile
import threading
import time

BODY = b'synthetic data-centre list\n'
ETAG = '"' + sha256(BODY).hexdigest() + '"'


class DataCentre(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'

    def log_message(self, *_):
        pass

    def do_GET(self):
        if self.headers.get('If-None-Match') == ETAG:
            self.send_response(304)
            self.send_header('ETag', ETAG)
            self.send_header('Content-Length', '0')
            self.end_headers()
            return
        self.send_response(200)
        self.send_header('ETag', ETAG)
        self.send_header('Content-Length', str(len(BODY)))
        self.end_headers()
        self.wfile.write(BODY)


def free_port():
    with socket.socket() as peer:
        peer.bind(('127.0.0.1', 0))
        return peer.getsockname()[1]


def sync_runs():
    with socket.create_connection(('127.0.0.1', 8081), timeout=2) as peer:
        peer.settimeout(2)
        peer.sendall(b'GET /metrics HTTP/1.1\r\nHost: hub.venue.lan\r\n\r\n')
        data = bytearray()
        while block := peer.recv(65536):
            data.extend(block)
    return {outcome.decode(): int(count) for outcome, count in re.findall(
        rb'gatepost_dc_sync_attempts_total\{outcome="(\w+)"\} (\d+)', data)}


with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    tickets = root / 'tickets.txt'
    tickets.write_text('GP-000000000000\n')
    server = ThreadingHTTPServer(('127.0.0.1', 8080), DataCentre)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    env = dict(os.environ, GATEPOST_SYNC='1', GATEPOST_STATUS='1',
               GATEPOST_DC_HOST='127.0.0.1', GATEPOST_REPORT_FILE=str(root / 'reports.txt'))
    hub = subprocess.Popen([sys.argv[1], str(tickets), str(free_port()), 'pool'], env=env,
                           stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    try:
        assert hub.stdout.readline().startswith(b'listening=')
        deadline = time.monotonic() + 12
        runs = {}
        while time.monotonic() < deadline:
            try:
                runs = sync_runs()
            except OSError:
                runs = {}
            if runs.get('success', 0) >= 1:
                break
            time.sleep(.1)
        assert runs.get('success', 0) >= 1 and runs.get('error') == 0, runs
    finally:
        hub.terminate()
        hub.wait(timeout=5)
        server.shutdown()
        server.server_close()
        for suffix in ('', '.etag', '.part'):
            Path('/tmp/gatepost-tickets.gpb' + suffix).unlink(missing_ok=True)
