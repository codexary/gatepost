#!/usr/bin/env python3
"""A gate syncs the directory after it renames a new ticket list and its ETag into place."""
import hashlib
from http.server import BaseHTTPRequestHandler, HTTPServer
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import threading

from strace_calls import calls

BODY = b'GP-000000000001\nGP-000000000002\n'
DIGEST = hashlib.sha256(BODY).hexdigest()


class Tickets(BaseHTTPRequestHandler):
    def do_GET(self):
        self.send_response(200)
        self.send_header('Content-Length', str(len(BODY)))
        self.send_header('ETag', f'"{DIGEST}"')
        self.send_header('X-Content-SHA256', DIGEST)
        self.end_headers()
        self.wfile.write(BODY)

    def log_message(self, *_):
        pass


with tempfile.TemporaryDirectory() as temporary:
    root = Path(temporary)
    tickets = root / 'tickets.txt'
    tickets.write_text('GP-000000000001\n')
    server = HTTPServer(('127.0.0.1', 0), Tickets)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0))
        hub_port = sock.getsockname()[1]
    trace = root / 'trace.txt'
    # The first offline admission syncs the directory of its log; keep that out of root.
    offline = root / 'offline'
    offline.mkdir()
    env = dict(os.environ, GATEPOST_OFFLINE_FILE=str(offline / 'offline.log'),
               GATEPOST_TICKETS_URL=f'http://127.0.0.1:{server.server_port}/tickets',
               ASAN_OPTIONS='detect_leaks=0')
    try:
        run = subprocess.run(['strace', '-f', '-y', '-e', 'trace=/^(fsync|rename.*)$', '-o',
                              str(trace), sys.argv[1], '--hub', f'127.0.0.1:{hub_port}',
                              str(tickets)],
                             input='GP-000000000002\n', text=True, capture_output=True,
                             timeout=10, env=env)
    finally:
        server.shutdown()
        server.server_close()
    assert run.returncode == 0 and run.stdout == 'ACCEPT\n', run
    assert tickets.read_bytes() == BODY
    traced = calls(trace)
    renamed = [index for index, call in enumerate(traced) if call.startswith('rename')
               and call.endswith('= 0')
               and (f'"{tickets}"' in call or f'"{tickets}.etag"' in call)]
    synced = [index for index, call in enumerate(traced) if call.startswith('fsync(')
              and f'<{root}>' in call and call.endswith('= 0')]
    assert len(renamed) == 2, traced
    assert any(sync > max(renamed) for sync in synced), traced
