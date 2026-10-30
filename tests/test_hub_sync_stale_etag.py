#!/usr/bin/env python3
"""A stale saved ETag cannot turn a missing installed body into a permanent 304."""
from hashlib import sha256
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import subprocess
import sys
import tempfile
import threading

V1 = b'GP-000000000001\n'
V2 = b'GP-000000000002\n'
E2 = '"' + sha256(V2).hexdigest() + '"'
seen = []


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *_):
        pass

    def do_GET(self):
        seen.append(self.headers.get('If-None-Match'))
        if seen[-1] == E2:
            self.send_response(304)
            self.send_header('ETag', E2)
            self.end_headers()
            return
        self.send_response(200)
        self.send_header('ETag', E2)
        self.send_header('Content-Length', str(len(V2)))
        self.end_headers()
        self.wfile.write(V2)


server = ThreadingHTTPServer(('127.0.0.1', 0), Handler)
threading.Thread(target=server.serve_forever, daemon=True).start()
try:
    with tempfile.TemporaryDirectory() as directory:
        output = Path(directory) / 'season.txt'
        output.write_bytes(V1)
        Path(str(output) + '.etag').write_text(E2 + '\n')
        run = subprocess.run([sys.argv[1],
                              f'http://127.0.0.1:{server.server_port}/season.txt', str(output)],
                             capture_output=True, timeout=12)
        assert run.returncode == 0, f'hub-sync failed: {run.stderr!r}'
        assert seen and seen[0] is None, f'first GET was conditional: {seen!r}'
        assert output.read_bytes() == V2, 'output did not install v2'
        assert Path(str(output) + '.etag').read_text() == E2 + '\n', 'saved ETag is not E2'
finally:
    server.shutdown()
    server.server_close()
