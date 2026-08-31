#!/usr/bin/env python3
"""hub-sync flushes the download, then syncs the directory after each rename into place."""
from hashlib import sha256
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import threading

from strace_calls import calls

DATA = b'GPST0001' + b'\0' * 64
ETAG = '"' + sha256(DATA).hexdigest() + '"'


class Handler(BaseHTTPRequestHandler):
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
        self.send_header('Content-Length', str(len(DATA)))
        self.end_headers()
        self.wfile.write(DATA)


server = ThreadingHTTPServer(('127.0.0.1', 0), Handler)
threading.Thread(target=server.serve_forever, daemon=True).start()
try:
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        out = root / 'tickets.gpb'
        trace = root / 'trace.txt'
        run = subprocess.run(['strace', '-f', '-y', '-e', 'trace=/^(fsync|rename.*)$', '-o',
                              str(trace), sys.argv[1],
                              f'http://127.0.0.1:{server.server_port}/tickets.gpb', str(out)],
                             capture_output=True, timeout=10,
                             env=dict(os.environ, ASAN_OPTIONS='detect_leaks=0'))
        assert run.returncode == 0 and out.read_bytes() == DATA, run
        assert (root / 'tickets.gpb.etag').read_text() == ETAG + '\n'
        traced = calls(trace)

        def first(predicate, after=-1):
            return next((index for index, call in enumerate(traced)
                         if index > after and predicate(call)), None)

        def directory_sync(call):
            return call.startswith('fsync(') and f'<{root}>' in call and call.endswith('= 0')

        flushed = first(lambda call: call.startswith('fsync(') and f'<{out}.part>' in call
                        and call.endswith('= 0'))
        installed = first(lambda call: call.startswith('rename') and f'"{out}"' in call
                          and call.endswith('= 0'))
        assert flushed is not None and installed is not None and flushed < installed, traced
        assert first(directory_sync, installed) is not None, traced
        # Each rename into place is followed by a directory sync before the next rename.
        renames = [index for index, call in enumerate(traced) if call.startswith('rename')
                   and call.endswith('= 0')]
        assert any(f'"{out}.etag"' in traced[index] for index in renames), traced
        for position, index in enumerate(renames):
            following = renames[position + 1] if position + 1 < len(renames) else len(traced)
            synced = first(directory_sync, index)
            assert synced is not None and synced < following, (traced[index], traced)
finally:
    server.shutdown()
    server.server_close()
