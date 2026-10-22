#!/usr/bin/env python3
"""Show that a later TLS HELLO can rename a gate1 connection to gate2."""
import os
from pathlib import Path
import select
import socket
import ssl
import struct
import subprocess
import sys
import tempfile
import time


SOURCE = Path(__file__).resolve().parents[1]
HEADER = struct.Struct('!4sBBHII')
STATUS = ('127.0.0.1', 8081)


class TestError(Exception):
    pass


def remaining(deadline):
    left = deadline - time.monotonic()
    if left <= 0:
        raise TestError('test deadline expired')
    return left


def free_port():
    with socket.socket() as peer:
        peer.bind(('127.0.0.1', 0))
        return peer.getsockname()[1]


def exact_or_eof(peer, count, deadline):
    data = bytearray()
    while len(data) < count:
        peer.settimeout(min(2, remaining(deadline)))
        block = peer.recv(count - len(data))
        if not block:
            if data:
                raise TestError('partial reply frame')
            return None
        data.extend(block)
    return bytes(data)


def send(peer, kind, payload, number, deadline):
    peer.settimeout(min(2, remaining(deadline)))
    peer.sendall(HEADER.pack(b'GTP1', 2, kind, 0, len(payload), number) + payload)


def reply(peer, number, deadline):
    header = exact_or_eof(peer, HEADER.size, deadline)
    if header is None:
        return None
    magic, version, kind, flags, length, received = HEADER.unpack(header)
    if (magic, version, flags, received) != (b'GTP1', 2, 0, number) or length > 4096:
        raise TestError(f'invalid reply header: {header!r}')
    payload = exact_or_eof(peer, length, deadline) if length else b''
    if payload is None:
        raise TestError('reply frame ended before its payload')
    return kind, payload


def expect_reply(peer, number, kind, payload, deadline):
    got = reply(peer, number, deadline)
    if got != (kind, payload):
        raise TestError(f'expected reply {(kind, payload)!r}, got {got!r}')


def metrics(deadline):
    with socket.create_connection(STATUS, timeout=min(2, remaining(deadline))) as peer:
        peer.settimeout(min(2, remaining(deadline)))
        peer.sendall(b'GET /metrics HTTP/1.1\r\nHost: 127.0.0.1:8081\r\nConnection: close\r\n\r\n')
        response = bytearray()
        while True:
            peer.settimeout(min(2, remaining(deadline)))
            block = peer.recv(65536)
            if not block:
                break
            response.extend(block)
            if len(response) > 1048576:
                raise TestError('metrics response too large')
    head, separator, body = bytes(response).partition(b'\r\n\r\n')
    if not separator or not head.startswith(b'HTTP/1.1 200 '):
        raise TestError(f'bad /metrics response: {head[:100]!r}')
    return body.decode('ascii').splitlines()


def snapshot(state, deadline, phase):
    if not state.exists():
        raise TestError(f'{phase}: alert state file is missing')
    entries = [line.split() for line in state.read_text().splitlines()]
    if any(len(entry) != 4 for entry in entries):
        raise TestError(f'{phase}: malformed alert state file')
    if not any(entry[0] == 'gate1' for entry in entries):
        raise TestError(f'{phase}: gate1 is missing from alert state')
    gate2_state = [' '.join(entry) for entry in entries if entry[0] == 'gate2']
    gate2_metrics = [line for line in metrics(deadline)
                     if line.startswith('gatepost_connected_gates{gate="gate2"} ')]
    for line in gate2_state:
        print(f'{phase} state: {line}', flush=True)
    for line in gate2_metrics:
        print(f'{phase} /metrics: {line}', flush=True)
    return bool(gate2_state), any(line.endswith(' 1') for line in gate2_metrics)


def connect(context, port, deadline):
    raw = socket.create_connection(('127.0.0.1', port),
                                   timeout=min(2, remaining(deadline)))
    try:
        raw.settimeout(min(2, remaining(deadline)))
        peer = context.wrap_socket(raw, server_hostname='hub.venue.lan')
        peer.settimeout(min(2, remaining(deadline)))
        return peer
    except BaseException:
        raw.close()
        raise


def start_hub(binary, tickets, port, env, log, deadline):
    hub = subprocess.Popen([binary, str(tickets), str(port), 'pool'], env=env,
                           stdout=subprocess.PIPE, stderr=log)
    try:
        line = bytearray()
        while not line.endswith(b'\n'):
            if not select.select([hub.stdout], [], [], min(4, remaining(deadline)))[0]:
                raise TestError('hub startup timed out')
            block = os.read(hub.stdout.fileno(), 1)
            if not block or len(line) > 200:
                raise TestError(f'hub exited before startup: {hub.poll()}')
            line.extend(block)
        if not line.startswith(f'listening=127.0.0.1:{port} mode=pool '.encode()):
            raise TestError(f'unexpected hub startup: {line!r}')
        return hub
    except BaseException:
        stop_hub(hub)
        raise


def stop_hub(hub):
    if hub.poll() is None:
        hub.terminate()
    try:
        hub.communicate(timeout=2)
    except subprocess.TimeoutExpired:
        hub.kill()
        hub.communicate(timeout=2)


def run(binary, root, deadline):
    certs = root / 'certs'
    subprocess.run(['sh', str(SOURCE / 'lab/device-certs.sh'), str(certs)],
                   check=True, capture_output=True, timeout=min(8, remaining(deadline)))
    tickets = root / 'tickets.txt'
    tickets.write_text('GP-000000000001\n')
    state = root / 'alerts.state'
    config = root / 'hub.conf'
    config.write_text(f'smtp_url=smtp://127.0.0.1:{free_port()}\n'
                      f'smtp_ca={certs / "hub/ca.pem"}\n'
                      'smtp_from=alerts@elsworne.example\n'
                      'smtp_to=manager@elsworne.example\n'
                      f'state_file={state}\nalert_after_seconds=3600\n')
    context = ssl.create_default_context(ssl.Purpose.SERVER_AUTH,
                                         cafile=str(certs / 'hub/ca.pem'))
    context.minimum_version = ssl.TLSVersion.TLSv1_3
    context.load_cert_chain(str(certs / 'gate1/chain.pem'),
                            str(certs / 'gate1/key.pem'))
    env = {key: value for key, value in os.environ.items()
           if not key.startswith('GATEPOST_')}
    env.update(GATEPOST_TLS_CA=str(certs / 'hub/ca.pem'),
               GATEPOST_TLS_CERT=str(certs / 'hub/chain.pem'),
               GATEPOST_TLS_KEY=str(certs / 'hub/key.pem'),
               GATEPOST_ALERTS='1', GATEPOST_HUB_CONFIG=str(config),
               GATEPOST_STATUS='1')
    log_path = root / 'hub.log'
    with log_path.open('wb') as log:
        port = free_port()
        hub = start_hub(binary, tickets, port, env, log, deadline)
        try:
            with connect(context, port, deadline) as peer:
                send(peer, 7, b'gate1', 1, deadline)
                expect_reply(peer, 1, 8, b'OK', deadline)
                send(peer, 7, b'gate1', 2, deadline)
                expect_reply(peer, 2, 8, b'OK', deadline)
                send(peer, 5, b'', 3, deadline)
                got = reply(peer, 3, deadline)
                if got is None or got[0] != 6 or not got[1].startswith(b'scans='):
                    raise TestError(f'same_gate CONFIG reply: {got!r}')
            print('case=same_gate passed', flush=True)
            log.flush()
            log_start = log_path.stat().st_size
            observations = []
            with connect(context, port, deadline) as peer:
                send(peer, 7, b'gate1', 1, deadline)
                expect_reply(peer, 1, 8, b'OK', deadline)
                send(peer, 7, b'gate2', 2, deadline)
                observations.append(snapshot(state, deadline, 'right_after_hello'))
                got = reply(peer, 2, deadline)
                if got is None:
                    print('reply: no frame; EOF', flush=True)
                else:
                    print(f'reply: type={got[0]} payload={got[1]!r}', flush=True)
                observations.append(snapshot(state, deadline, 'before_client_close'))
            observations.append(snapshot(state, deadline, 'after_close'))
            accepted = got is not None or any(state_seen or connected
                                               for state_seen, connected in observations)
            if accepted:
                print('result: the hub accepted a second HELLO naming gate2', flush=True)
                return 1
            log.flush()
            mismatch = b'level=WARN event=tls_identity state=hello_mismatch gate=gate1'
            if mismatch not in log_path.read_bytes()[log_start:]:
                raise TestError('other_gate closed without a new hello_mismatch log')
            print('result: a second HELLO for another gate was refused', flush=True)
            return 0
        finally:
            stop_hub(hub)


def main():
    if len(sys.argv) != 2:
        raise TestError('usage: test_second_hello.py GATE-HUB')
    deadline = time.monotonic() + 15
    with tempfile.TemporaryDirectory() as directory:
        return run(os.path.abspath(sys.argv[1]), Path(directory), deadline)


if __name__ == '__main__':
    try:
        sys.exit(main())
    except Exception as error:
        print(f'error: {error}', flush=True)
        sys.exit(2)
