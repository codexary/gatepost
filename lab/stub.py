#!/usr/bin/env python3
"""Synthetic data-centre API used only by the venue lab."""
from hashlib import sha256
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import argparse
import re
import ssl
import subprocess
import sys
import tempfile
import threading
import time

HUB_URI = 'urn:elsworne:gatepost:hub:hub01'
DATA = b''
ETAG = ''
SEASON = None


class SeasonPublisher:
    def __init__(self, generated, count, extra=None):
        self.generated = generated
        self.count = count
        self.extra = extra
        self.value = (generated, '"' + sha256(generated).hexdigest() + '"')
        self.fingerprint = None
        if extra is not None:
            self.refresh(log=False)

    def refresh(self, log=True):
        try:
            stat = self.extra.stat()
            fingerprint = (stat.st_ino, stat.st_size, stat.st_mtime_ns)
        except FileNotFoundError:
            fingerprint = None
        except OSError:
            print(f'time={time.time_ns() // 1000} level=ERROR event=season '
                  'state=rejected reason=stat_failed', file=sys.stderr, flush=True)
            return
        if fingerprint == self.fingerprint:
            return
        self.fingerprint = fingerprint
        try:
            extra = self.extra.read_bytes() if fingerprint is not None else b''
            lines = extra.splitlines(keepends=True)
            for line in lines:
                if not line.endswith(b'\n'):
                    raise ValueError('missing_newline')
                if b'\0' in line:
                    raise ValueError('nul')
                if len(line) - 1 > 511:
                    raise ValueError('line_too_long')
        except (OSError, ValueError) as exc:
            reason = str(exc) if isinstance(exc, ValueError) else 'read_failed'
            print(f'time={time.time_ns() // 1000} level=ERROR event=season '
                  f'state=rejected reason={reason}', file=sys.stderr, flush=True)
            return
        body = self.generated + extra
        self.value = (body, '"' + sha256(body).hexdigest() + '"')
        if log:
            print(f'time={time.time_ns() // 1000} level=INFO event=season '
                  f'state=published count={self.count + len(lines)} bytes={len(body)}',
                  file=sys.stderr, flush=True)

    def watch(self):
        while True:
            time.sleep(0.5)
            self.refresh()

class Handler(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'

    def do_GET(self):
        if isinstance(self.connection, ssl.SSLSocket):
            names = self.connection.getpeercert().get('subjectAltName', ())
            if ('URI', HUB_URI) not in names:
                self.send_error(403)
                return
        if self.path == '/season.txt' and SEASON is not None:
            data, etag = SEASON.value
            content_type = 'text/plain; charset=us-ascii'
        elif self.path in ('/tickets.gpb', '/tickets-chunked.gpb'):
            data, etag = DATA, ETAG
            content_type = 'application/octet-stream'
        else:
            self.send_error(404)
            return
        if self.headers.get('If-None-Match') == etag:
            self.send_response(304)
            self.send_header('ETag', etag)
            self.send_header('Content-Length', '0')
            self.end_headers()
            return
        start = 0
        range_header = self.headers.get('Range')
        if range_header and self.headers.get('If-Range') in (None, etag):
            match = re.fullmatch(r'bytes=(\d+)-', range_header)
            if not match:
                self.send_error(400)
                return
            start = int(match.group(1))
            if start >= len(data):
                self.send_response(416)
                self.send_header('Content-Range', f'bytes */{len(data)}')
                self.send_header('Content-Length', '0')
                self.end_headers()
                return
        body = memoryview(data)[start:]
        self.send_response(206 if start else 200)
        self.send_header('Content-Type', content_type)
        self.send_header('ETag', etag)
        self.send_header('Accept-Ranges', 'bytes')
        if start:
            self.send_header('Content-Range', f'bytes {start}-{len(data)-1}/{len(data)}')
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


def sign_season(key, count, signer):
    with tempfile.TemporaryDirectory() as directory:
        csv = Path(directory) / 'tickets.csv'
        signed = Path(directory) / 'tickets.txt'
        with csv.open('w', encoding='ascii', newline='\n') as rows:
            for number in range(count):
                rows.write(f'event7,GP-{number:012d},seat-{number}\n')
        started = time.monotonic_ns()
        with signed.open('wb') as output:
            subprocess.run([str(signer), 'sign', str(key), 'season1', str(csv)],
                           stdout=output, stderr=subprocess.PIPE, check=True)
        sign_ms = (time.monotonic_ns() - started) // 1_000_000
        data = signed.read_bytes()
        if len(data.splitlines()) != count or (count and not data.endswith(b'\n')):
            raise ValueError(f'signer returned {len(data.splitlines())} lines; expected {count}')
    return data, sign_ms


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data', type=Path, default=Path('/src/lab/data/tickets.gpb'))
    parser.add_argument('--plain-port', type=int, default=8080)
    parser.add_argument('--tls-port', type=int, default=8443)
    parser.add_argument('--credentials-dir', type=Path, default=Path('/etc/gatepost/tls'))
    parser.add_argument('--season-key', type=Path)
    parser.add_argument('--season-count', type=int, default=20000)
    parser.add_argument('--season-extra', type=Path)
    parser.add_argument('--season-signer', type=Path,
                        default=Path('/src/build/debug/ticket_sign'))
    args = parser.parse_args()

    global DATA, ETAG, SEASON
    DATA = args.data.read_bytes()
    ETAG = '"' + sha256(DATA).hexdigest() + '"'
    if args.season_key is not None:
        if args.season_count < 0:
            parser.error('--season-count must be non-negative')
        try:
            generated, sign_ms = sign_season(args.season_key, args.season_count,
                                             args.season_signer)
        except (OSError, subprocess.CalledProcessError, ValueError) as exc:
            print(f'season signing failed: {exc}', file=sys.stderr)
            return 1
        SEASON = SeasonPublisher(generated, args.season_count, args.season_extra)
        body, _ = SEASON.value
        published_count = body.count(b'\n')
        print(f'time={time.time_ns() // 1000} level=INFO event=season '
              f'state=published count={published_count} bytes={len(body)} '
              f'sign_ms={sign_ms}', file=sys.stderr, flush=True)
        if args.season_extra is not None:
            threading.Thread(target=SEASON.watch, daemon=True).start()
    elif args.season_extra is not None:
        parser.error('--season-extra requires --season-key')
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
