#!/usr/bin/env python3
"""The hub logs an installed season only after its file and directory are synced."""
from hashlib import sha256
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import threading
import time

from strace_calls import calls, stop_traced

BODY = b'GP-000000000002\n'
ETAG = '"' + sha256(BODY).hexdigest() + '"'
OUTPUT = Path('/tmp/gatepost-season.txt')


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *_):
        pass

    def do_GET(self):
        if self.path != '/season.txt':
            self.send_error(404)
            return
        if self.headers.get('If-None-Match') == ETAG:
            self.send_response(304)
            self.send_header('ETag', ETAG)
            self.end_headers()
            return
        self.send_response(200)
        self.send_header('ETag', ETAG)
        self.send_header('Content-Length', str(len(BODY)))
        self.end_headers()
        self.wfile.write(BODY)


def clean():
    for suffix in ('', '.etag', '.part'):
        Path(str(OUTPUT) + suffix).unlink(missing_ok=True)


clean()
server = ThreadingHTTPServer(('127.0.0.1', 8080), Handler)
threading.Thread(target=server.serve_forever, daemon=True).start()
try:
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        start = root / 'start.txt'
        start.write_text('GP-000000000001\n')
        trace = root / 'trace.txt'
        log = root / 'hub.log'
        with socket.socket() as listener:
            listener.bind(('127.0.0.1', 0))
            port = listener.getsockname()[1]
        env = dict(os.environ, GATEPOST_SYNC='1', GATEPOST_DC_HOST='127.0.0.1',
                   GATEPOST_REPORT_FILE=str(root / 'reports'), ASAN_OPTIONS='detect_leaks=0')
        with log.open('wb') as errors:
            hub = subprocess.Popen(['strace', '-f', '-y', '-s', '256', '-e', 'trace=/^(fsync|rename.*|write)$',
                                    '-o', str(trace), sys.argv[1], str(start), str(port), 'pool'],
                                   env=env, stdout=subprocess.PIPE, stderr=errors)
            try:
                assert hub.stdout.readline().startswith(b'listening='), 'hub did not start'
                deadline = time.monotonic() + 15
                while time.monotonic() < deadline:
                    if b'event=season_list state=installed' in log.read_bytes():
                        break
                    if hub.poll() is not None:
                        break
                    time.sleep(.05)
            finally:
                if hub.poll() is None:
                    stop_traced(hub)
        assert b'event=season_list state=installed' in log.read_bytes(), \
            'missing season_list state=installed log line'
        traced = calls(trace)

        def first(predicate, after=-1):
            return next((i for i, call in enumerate(traced) if i > after and predicate(call)), None)

        flushed = first(lambda c: c.startswith('fsync(') and f'<{OUTPUT}.part>' in c
                        and c.endswith('= 0'))
        assert flushed is not None, 'missing successful fsync of season .part file'
        renamed = first(lambda c: c.startswith('rename') and f'"{OUTPUT}.part"' in c
                        and f'"{OUTPUT}"' in c and c.endswith('= 0'), flushed)
        assert renamed is not None, 'missing rename of season .part after its fsync'
        synced = first(lambda c: c.startswith('fsync(') and '</tmp>' in c
                       and c.endswith('= 0'), renamed)
        assert synced is not None, 'missing /tmp directory fsync after season rename'
        logged = first(lambda c: c.startswith('write(2') and 'state=installed' in c, synced)
        assert logged is not None, 'season install log was not written after directory fsync'
finally:
    server.shutdown()
    server.server_close()
    clean()
