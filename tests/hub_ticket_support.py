"""Shared setup for the hub ticket-list regression tests."""

from contextlib import contextmanager
from hashlib import sha256
from http.client import HTTPConnection
from pathlib import Path
import os
import socket
import subprocess
import time

STATUS_PORT = 8081


class SetupError(Exception):
    pass


def free_port():
    with socket.socket() as peer:
        peer.bind(('127.0.0.1', 0))
        return peer.getsockname()[1]


def require_free(port):
    try:
        with socket.socket() as peer:
            # Like the hub's own listeners: a closed connection in TIME_WAIT is not a listener.
            peer.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            peer.bind(('0.0.0.0', port))
    except OSError as exc:
        raise SetupError(f'port {port} is in use: {exc}') from exc


def keys(root, signer):
    public, secret = root / 'public.hex', root / 'secret.hex'
    subprocess.run([signer, 'keygen', str(public), str(secret)], check=True,
                   capture_output=True, timeout=10)
    keyring = root / 'tickets-public.txt'
    keyring.write_text('season1:' + public.read_text(encoding='ascii'), encoding='ascii')
    return secret, keyring


def sign_rows(root, signer, secret, name, rows):
    csv = root / f'{name}.csv'
    signed = root / f'{name}.txt'
    count = 0
    with csv.open('w', encoding='ascii', newline='\n') as output:
        for number, seat in rows:
            output.write(f'event7,GP-{number:012d},{seat}\n')
            count += 1
    with signed.open('wb') as output:
        subprocess.run([signer, 'sign', str(secret), 'season1', str(csv)],
                       stdout=output, stderr=subprocess.PIPE, check=True, timeout=120)
    data = signed.read_bytes()
    if len(data.splitlines()) != count or (count and not data.endswith(b'\n')):
        raise SetupError(f'signer produced an invalid {name} list')
    return data


def sign_range(root, signer, secret, name, start, stop):
    return sign_rows(root, signer, secret, name,
                     ((number, f'seat-{number}') for number in range(start, stop)))


def environment(root, keyring, **settings):
    env = {name: value for name, value in os.environ.items()
           if not name.startswith('GATEPOST_')}
    env.update(GATEPOST_PUBLIC_KEYS=str(keyring), GATEPOST_EVENT_ID='event7',
               GATEPOST_REPORT_FILE=str(root / 'reports'), **settings)
    return env


def http_get(port, path, timeout=5):
    client = HTTPConnection('127.0.0.1', port, timeout=timeout)
    try:
        client.request('GET', path, headers={'Host': f'127.0.0.1:{port}'})
        reply = client.getresponse()
        status = reply.status
        headers = {name.lower(): value for name, value in reply.getheaders()}
        body = reply.read()
        return status, headers, body
    finally:
        client.close()


def expected_etag(data):
    return '"' + sha256(data).hexdigest() + '"'


def metric(body, name):
    prefix = name.encode('ascii') + b' '
    matches = [line[len(prefix):] for line in body.splitlines()
               if line.startswith(prefix)]
    if len(matches) != 1 or not matches[0].isdigit():
        raise SetupError(f'missing or duplicate metric {name}')
    return int(matches[0])


def metrics():
    status, _, body = http_get(STATUS_PORT, '/metrics')
    if status != 200:
        raise SetupError(f'/metrics returned HTTP {status}')
    return body


def scan(port, signed_line):
    barcode = signed_line.rstrip(b'\n')
    if b'\n' in barcode or not barcode:
        raise SetupError('invalid signed scan line')
    with socket.create_connection(('127.0.0.1', port), timeout=3) as peer:
        peer.settimeout(3)
        peer.sendall(b'SCAN ' + barcode + b'\n')
        reply = bytearray()
        while not reply.endswith(b'\n') and len(reply) < 32:
            part = peer.recv(32 - len(reply))
            if not part:
                break
            reply.extend(part)
    if bytes(reply) not in (b'ACCEPT\n', b'REJECT\n'):
        raise SetupError(f'hub returned an invalid scan reply: {bytes(reply)!r}')
    return bytes(reply).strip().decode('ascii')


@contextmanager
def running_hub(root, binary, source, keyring, **settings):
    require_free(STATUS_PORT)
    port = free_port()
    log = root / f'hub-{source.stem}.log'
    with log.open('wb') as output:
        hub = subprocess.Popen([binary, str(source), str(port), 'pool'],
                               env=environment(root, keyring, GATEPOST_STATUS='1', **settings),
                               stdout=output, stderr=output)
        try:
            deadline = time.monotonic() + 15
            while time.monotonic() < deadline:
                if hub.poll() is not None:
                    raise SetupError(f'hub exited during startup ({hub.returncode}): '
                                     f'{log.read_text(errors="replace")[-500:]}')
                try:
                    status, _, _ = http_get(STATUS_PORT, '/metrics', timeout=.5)
                    with socket.create_connection(('127.0.0.1', port), timeout=.5):
                        if status == 200:
                            break
                except OSError:
                    pass
                time.sleep(.05)
            else:
                raise SetupError('hub status and gate listeners did not start')
            yield hub, port
        finally:
            if hub.poll() is None:
                hub.terminate()
            try:
                hub.wait(timeout=5)
            except subprocess.TimeoutExpired:
                hub.kill()
                hub.wait(timeout=5)
