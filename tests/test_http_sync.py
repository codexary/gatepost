#!/usr/bin/env python3
"""Reject corrupted and misaligned HTTP resumes before installation."""
from hashlib import sha256
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import os
import socket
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
    shutdown = threading.Thread(target=server.shutdown, daemon=True)
    shutdown.start()
    shutdown.join(timeout=3)
    assert not shutdown.is_alive(), 'plaintext test server did not stop'
    server.server_close()


def free_port():
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0))
        return sock.getsockname()[1]


def wait_for_port(process, port):
    deadline = time.monotonic() + 5
    while time.monotonic() < deadline:
        assert process.poll() is None, 'data-centre stub exited during startup'
        try:
            with socket.create_connection(('127.0.0.1', port), timeout=.2):
                return
        except OSError:
            time.sleep(.05)
    raise AssertionError(f'data-centre stub did not listen on {port}')


def real_stub_tls_tests():
    root = Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory() as directory:
        temporary = Path(directory)
        certificates = temporary / 'certificates'
        subprocess.run(['sh', str(root / 'lab/device-certs.sh'), str(certificates)],
                       check=True, capture_output=True, timeout=30)
        data = temporary / 'tickets.gpb'
        data.write_bytes(DATA)
        plain_port, tls_port = free_port(), free_port()
        while tls_port == plain_port:
            tls_port = free_port()
        command = [sys.executable, str(root / 'lab/stub.py'),
                   '--data', str(data), '--plain-port', str(plain_port),
                   '--tls-port', str(tls_port), '--credentials-dir',
                   str(certificates / 'dc')]
        log_path = temporary / 'stub.log'
        with log_path.open('wb') as log:
            process = subprocess.Popen(command, stdout=subprocess.DEVNULL, stderr=log)
            try:
                wait_for_port(process, plain_port)
                wait_for_port(process, tls_port)

                def sync(url, output, identity=None, timeout=18):
                    env = os.environ.copy()
                    for key in ('GATEPOST_TLS_CA', 'GATEPOST_TLS_CERT',
                                'GATEPOST_TLS_KEY', 'CURL_CA_BUNDLE'):
                        env.pop(key, None)
                    if identity:
                        folder = certificates / identity
                        env.update(GATEPOST_TLS_CA=str(folder / 'ca.pem'),
                                   GATEPOST_TLS_CERT=str(folder / 'chain.pem'),
                                   GATEPOST_TLS_KEY=str(folder / 'key.pem'))
                    elif url.startswith('https:'):
                        env['CURL_CA_BUNDLE'] = str(certificates / 'dc/ca.pem')
                    env['GATEPOST_HTTP_VERBOSE'] = '1'
                    port = tls_port if url.startswith('https:') else plain_port
                    connect_to = f'api.elsworne.example:{port}:127.0.0.1:{port}'
                    return subprocess.run([SYNC, '--connect-to', connect_to,
                                           url, str(output)], env=env,
                                          capture_output=True, timeout=timeout)

                http_url = f'http://api.elsworne.example:{plain_port}/tickets.gpb'
                plain_output = temporary / 'plain.gpb'
                result = sync(http_url, plain_output)
                assert result.returncode == 0 and plain_output.read_bytes() == DATA, result.stderr

                logged_before = log_path.stat().st_size
                for port in (plain_port, tls_port):
                    for _ in range(20):
                        with socket.create_connection(('127.0.0.1', port), timeout=1):
                            pass
                        time.sleep(.05)  # Keep the test below the listener's short backlog.
                time.sleep(.5)  # Let the closed TLS connections finish in their own threads.
                assert log_path.stat().st_size == logged_before, \
                    'closed probes wrote to the stub log'

                https_url = f'https://api.elsworne.example:{tls_port}/tickets.gpb'
                hub_output = temporary / 'hub.gpb'
                started = time.monotonic()
                result = sync(https_url, hub_output, 'hub', timeout=3)
                assert result.returncode == 0 and hub_output.read_bytes() == DATA, result.stderr
                assert time.monotonic() - started < 3, 'closed probes held the stub listener'

                # A client that connects to the TLS port and never starts TLS must not hold the stub.
                with socket.create_connection(('127.0.0.1', tls_port), timeout=5):
                    started = time.monotonic()
                    result = sync(https_url, temporary / 'busy.gpb', 'hub')
                    waited = time.monotonic() - started
                assert result.returncode == 0 and waited < 3, (waited, result.stderr)

                gate_output = temporary / 'gate.gpb'
                result = sync(https_url, gate_output, 'gate1')
                assert result.returncode != 0 and not gate_output.exists(), result.stderr
                assert b'status=403' in result.stderr, result.stderr

                anonymous_output = temporary / 'anonymous.gpb'
                result = sync(https_url, anonymous_output)
                assert result.returncode != 0 and not anonymous_output.exists(), result.stderr
                assert b'status=0' in result.stderr, result.stderr
            finally:
                process.terminate()
                try:
                    process.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait(timeout=3)


real_stub_tls_tests()
