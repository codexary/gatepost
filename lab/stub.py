#!/usr/bin/env python3
"""Synthetic data-centre API used only by the venue lab."""
from hashlib import sha256
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import argparse
import re
import ssl
import sys
import threading
import time

HUB_URI = 'urn:elsworne:gatepost:hub:hub01'
DATA = b''
ETAG = ''

class Handler(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'

    def do_GET(self):
        if isinstance(self.connection, ssl.SSLSocket):
            names = self.connection.getpeercert().get('subjectAltName', ())
            if ('URI', HUB_URI) not in names:
                self.send_error(403)
                return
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


class TLSHTTPServer(ThreadingHTTPServer):
    def __init__(self, address, handler, context):
        self.context = context
        super().__init__(address, handler)

    def finish_request(self, request, client_address):
        # Handshake in the request's own thread: a client that never starts TLS
        # must not keep the listener from accepting the hub.
        request.settimeout(5)
        try:
            peer = self.context.wrap_socket(request, server_side=True)
        except OSError:
            return
        try:
            peer.settimeout(None)
            self.RequestHandlerClass(peer, client_address, self)
        finally:
            peer.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data', type=Path, default=Path('/src/lab/data/tickets.gpb'))
    parser.add_argument('--plain-port', type=int, default=8080)
    parser.add_argument('--tls-port', type=int, default=8443)
    parser.add_argument('--credentials-dir', type=Path, default=Path('/etc/gatepost/tls'))
    args = parser.parse_args()

    global DATA, ETAG
    DATA = args.data.read_bytes()
    ETAG = '"' + sha256(DATA).hexdigest() + '"'
    credentials = args.credentials_dir
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.minimum_version = ssl.TLSVersion.TLSv1_3
    context.maximum_version = ssl.TLSVersion.TLSv1_3
    context.load_cert_chain(credentials / 'chain.pem', credentials / 'key.pem')
    context.load_verify_locations(cafile=credentials / 'ca.pem')
    context.verify_mode = ssl.CERT_REQUIRED

    with ThreadingHTTPServer(('0.0.0.0', args.plain_port), Handler) as plain, \
            TLSHTTPServer(('0.0.0.0', args.tls_port), Handler, context) as tls:
        stopped = threading.Event()

        def serve(server):
            try:
                server.serve_forever()
            finally:
                stopped.set()

        for server in (plain, tls):
            threading.Thread(target=serve, args=(server,), daemon=True).start()
        stopped.wait()
        plain.shutdown()
        tls.shutdown()
    return 1


if __name__ == '__main__':
    sys.exit(main())
