#!/usr/bin/env python3
"""Reject corrupted and misaligned HTTP resumes before installation."""
from hashlib import sha256
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import subprocess
import sys
import tempfile
import threading
import time

SYNC = sys.argv[1]
DATA = b'GPST0001' + b'\0' * 64
ETAG = '"' + sha256(DATA).hexdigest() + '"'

class Handler(BaseHTTPRequestHandler):
    mode = 'good'
    seen_range = None
    seen_if_range = None
    def log_message(self, *_): pass
    def do_GET(self):
        if self.headers.get('If-None-Match') == ETAG:
            self.send_response(304)
            self.send_header('ETag', ETAG)
            self.send_header('Content-Length', '0')
            self.end_headers()
            return
        offset = int(self.headers.get('Range', 'bytes=0-').split('=')[1].split('-')[0])
        Handler.seen_range = self.headers.get('Range')
        Handler.seen_if_range = self.headers.get('If-Range')
        body = DATA[offset:]
        if self.mode == 'corrupt': body = b'x' * len(body)
        self.send_response(206 if offset else 200)
        self.send_header('ETag', ETAG)
        self.send_header('Content-Length', str(len(body)))
        if offset:
            start = offset + (1 if self.mode == 'wrong_range' else 0)
            self.send_header('Content-Range', f'bytes {start}-{len(DATA)-1}/{len(DATA)}')
        self.end_headers()
        self.wfile.write(body)

server = ThreadingHTTPServer(('127.0.0.1', 0), Handler)
threading.Thread(target=server.serve_forever, daemon=True).start()
url = f'http://127.0.0.1:{server.server_port}/tickets.gpb'
try:
    with tempfile.TemporaryDirectory() as directory:
        out = Path(directory) / 'tickets.gpb'
        part = Path(str(out) + '.part')
        meta = Path(str(out) + '.etag')
        part.write_bytes(DATA[:9]); meta.write_text(ETAG + '\n')
        Handler.mode = 'wrong_range'
        result = subprocess.run([SYNC, url, str(out)], capture_output=True, timeout=4)
        assert result.returncode != 0 and not out.exists(), result.stderr
        assert Handler.seen_range == 'bytes=9-' and Handler.seen_if_range == ETAG
        part.unlink()
        Handler.mode = 'corrupt'
        process = subprocess.Popen([SYNC, url, str(out)], stderr=subprocess.DEVNULL)
        time.sleep(.4)
        assert not out.exists(), 'corrupt SHA-256 was installed'
        process.terminate(); process.wait(timeout=3)
        part.unlink(missing_ok=True)
        Handler.mode = 'good'
        result = subprocess.run([SYNC, url, str(out)], capture_output=True, timeout=5)
        assert result.returncode == 0 and out.read_bytes() == DATA, result.stderr
        assert meta.read_text().strip() == ETAG
finally:
    server.shutdown(); server.server_close()
