#!/usr/bin/env python3
"""Synthetic data-centre API used only by the venue lab."""
from hashlib import sha256
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import re
import time

DATA = Path('/src/lab/data/tickets.gpb').read_bytes()
ETAG = '"' + sha256(DATA).hexdigest() + '"'

class Handler(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'

    def do_GET(self):
        if self.path not in ('/tickets.gpb', '/tickets-chunked.gpb'):
            self.send_error(404)
            return
        if self.headers.get('If-None-Match') == ETAG:
            self.send_response(304)
            self.send_header('ETag', ETAG)
            self.send_header('Content-Length', '0')
            self.end_headers()
            return
        start = 0
        range_header = self.headers.get('Range')
        if range_header and self.headers.get('If-Range') in (None, ETAG):
            match = re.fullmatch(r'bytes=(\d+)-', range_header)
            if not match:
                self.send_error(400)
                return
            start = int(match.group(1))
            if start >= len(DATA):
                self.send_response(416)
                self.send_header('Content-Range', f'bytes */{len(DATA)}')
                self.send_header('Content-Length', '0')
                self.end_headers()
                return
        body = memoryview(DATA)[start:]
        self.send_response(206 if start else 200)
        self.send_header('Content-Type', 'application/octet-stream')
        self.send_header('ETag', ETAG)
        self.send_header('Accept-Ranges', 'bytes')
        if start:
            self.send_header('Content-Range', f'bytes {start}-{len(DATA)-1}/{len(DATA)}')
        chunked = self.path == '/tickets-chunked.gpb'
        self.send_header('Transfer-Encoding' if chunked else 'Content-Length',
                         'chunked' if chunked else str(len(body)))
        self.end_headers()
        try:
            for offset in range(0, len(body), 65536):
                block = body[offset:offset + 65536]
                if chunked:
                    self.wfile.write(f'{len(block):X}\r\n'.encode())
                self.wfile.write(block)
                if chunked:
                    self.wfile.write(b'\r\n')
                self.wfile.flush()
                time.sleep(0.005)
            if chunked:
                self.wfile.write(b'0\r\n\r\n')
                self.wfile.flush()
        except (BrokenPipeError, ConnectionResetError):
            pass

ThreadingHTTPServer(('0.0.0.0', 8080), Handler).serve_forever()
