#!/usr/bin/env python3
"""Describe the progress fields expected on stalled ticket fetches."""
import os
from pathlib import Path
import socket
import ssl
import subprocess
import sys
import tempfile
import threading


SOURCE = Path(__file__).resolve().parents[1]
OLD_LIST = b'GP-999999999999\n'
CASES = ('body_stall', 'handshake_stall')


class SetupError(Exception):
    pass


class StalledHub:
    def __init__(self, certs, case):
        self.case = case
        self.context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        self.context.load_cert_chain(str(certs / 'hub/chain.pem'),
                                     str(certs / 'hub/key.pem'))
        self.context.load_verify_locations(cafile=str(certs / 'hub/ca.pem'))
        self.context.verify_mode = ssl.CERT_REQUIRED
        self.listener = socket.socket()
        try:
            # Earlier tests leave hub connections on 8444 in TIME_WAIT.
            self.listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            self.listener.bind(('127.0.0.1', 8444))
            self.listener.listen(1)
            self.listener.settimeout(.1)
        except BaseException:
            self.listener.close()
            raise
        self.finished = threading.Event()
        self.accepted = False
        self.request = b''
        self.error = None
        self.thread = threading.Thread(target=self.serve, daemon=True)
        self.thread.start()

    def serve(self):
        try:
            while not self.finished.is_set():
                try:
                    peer, _ = self.listener.accept()
                    break
                except socket.timeout:
                    continue
            else:
                return
            with peer:
                self.accepted = True
                if self.case == 'body_stall':
                    peer.settimeout(2)
                    with self.context.wrap_socket(peer, server_side=True) as tls:
                        while b'\r\n\r\n' not in self.request:
                            part = tls.recv(4096)
                            if not part:
                                raise SetupError('gate closed before sending the HTTP request')
                            self.request += part
                            if len(self.request) > 65536:
                                raise SetupError('gate sent an oversized HTTP request')
                        digest = b'0' * 64
                        tls.sendall(b'HTTP/1.1 200 OK\r\nContent-Length: 65536\r\n'
                                    b'ETag: "' + digest + b'"\r\n'
                                    b'X-Content-SHA256: ' + digest + b'\r\n\r\n'
                                    + b'x' * 4096)
                        self.finished.wait()
                else:
                    self.finished.wait()
        except BaseException as exc:
            self.error = exc

    def close(self):
        self.finished.set()
        self.thread.join(timeout=3)
        self.listener.close()
        if self.thread.is_alive():
            raise SetupError(f'{self.case}: fake hub did not stop')
        if self.error is not None:
            raise SetupError(f'{self.case}: fake hub failed: {self.error}')
        if not self.accepted:
            raise SetupError(f'{self.case}: fake hub saw no TCP connection')
        if self.case == 'body_stall' and not self.request.startswith(b'GET /tickets HTTP/1.1\r\n'):
            raise SetupError(f'{self.case}: expected GET /tickets, saw {self.request!r}')


def fields(line):
    result = []
    for token in line.split():
        if '=' not in token:
            return None
        key, value = token.split('=', 1)
        if not key or any(key == name for name, _ in result):
            return None
        result.append((key, value))
    if ('level', 'WARN') not in result or sum(key == 'level' for key, _ in result) != 1:
        return None
    return [(key, value) for key, value in result if key not in ('time', 'level')]


def classify(case, result, timed_out, local):
    lines = [line for line in result.stderr.splitlines()
             if 'event=ticket_fetch state=failed' in line]
    if timed_out:
        return 'unexpected', f'gate did not exit within 5 seconds; stderr={result.stderr!r}', lines
    contents = local.read_bytes()
    if contents != OLD_LIST:
        return 'unexpected', f'local list changed to {contents!r}', lines
    if result.returncode != 0:
        return 'unexpected', f'gate exited with status {result.returncode}; stderr={result.stderr!r}', lines
    if len(lines) != 1:
        return 'unexpected', f'expected one failed fetch line, saw {len(lines)}; stderr={result.stderr!r}', lines
    observed = fields(lines[0])
    base = [('event', 'ticket_fetch'), ('state', 'failed'), ('http', '200' if case == 'body_stall' else '0'),
            ('curl', '28'), ('reason', 'timeout')]
    progress = ([('phase', 'body'), ('received', '4096'), ('expected', '65536')]
                if case == 'body_stall' else
                [('phase', 'tls'), ('received', '0'), ('expected', 'unknown')])
    if observed == base + progress:
        return 'pass', 'saw the expected ordered fields', lines
    if observed == base:
        return 'fails as today', 'saw only the current ordered fields', lines
    return 'unexpected', f'saw fields {observed!r}', lines


def run_case(binary, certs, work, case):
    local = work / f'{case}.txt'
    local.write_bytes(OLD_LIST)
    env = {key: value for key, value in os.environ.items()
           if not key.startswith('GATEPOST_')}
    role = certs / 'gate1'
    env.update(GATEPOST_TLS_CA=str(role / 'ca.pem'),
               GATEPOST_TLS_CERT=str(role / 'chain.pem'),
               GATEPOST_TLS_KEY=str(role / 'key.pem'))
    while True:
        with socket.socket() as unused:
            unused.bind(('127.0.0.1', 0))
            hub_port = unused.getsockname()[1]
        if hub_port != 8444:
            break
    hub = StalledHub(certs, case)
    timed_out = False
    try:
        try:
            result = subprocess.run([binary, '--gate-id', 'gate1', '--hub',
                                     f'127.0.0.1:{hub_port}', str(local)],
                                    env=env, input='', text=True, capture_output=True,
                                    timeout=5)
        except subprocess.TimeoutExpired as exc:
            timed_out = True
            result = subprocess.CompletedProcess(exc.cmd, -1, '',
                                                 (exc.stderr or b'').decode(errors='replace')
                                                 if isinstance(exc.stderr, bytes) else exc.stderr or '')
    finally:
        hub.close()
    return classify(case, result, timed_out, local)


def main(binary):
    outcomes = []
    with tempfile.TemporaryDirectory() as temporary:
        work = Path(temporary)
        certs = work / 'certs'
        subprocess.run(['sh', str(SOURCE / 'lab/device-certs.sh'), str(certs)],
                       check=True, capture_output=True, timeout=10)
        for case in CASES:
            status, detail, lines = run_case(binary, certs, work, case)
            outcomes.append(status)
            print(f'case {case}: {status}: {detail}', flush=True)
            for line in lines:
                print(f'  {line}', flush=True)
    if all(status == 'fails as today' for status in outcomes):
        print('result: stalled list downloads do not say how far they got')
        return 1
    if all(status == 'pass' for status in outcomes):
        print('result: stalled list downloads say how far they got')
        return 0
    print('result: mixed')
    return 1


if __name__ == '__main__':
    try:
        if len(sys.argv) != 2:
            raise SetupError('usage: test_ticket_fetch_progress.py <gated>')
        sys.exit(main(os.path.abspath(sys.argv[1])))
    except (SetupError, OSError, subprocess.SubprocessError, ssl.SSLError) as exc:
        print(f'error: {exc}', flush=True)
        sys.exit(2)
