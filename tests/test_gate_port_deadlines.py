#!/usr/bin/env python3
"""Show that silent clients can occupy the TLS gate port's entire worker pool."""
import os
from pathlib import Path
import re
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
# The plaintext gate port allows 10 s per whole request in gate_recv_message;
# the TLS handshake limit is the 1 s deadline the fix will add.
HANDSHAKE_LIMIT_S = 1
REQUEST_LIMIT_S = 10
HANDSHAKE_MARGIN_S = 2
REQUEST_MARGIN_S = 3
STARTUP_TIMEOUT_S = 5
SOCKET_TIMEOUT_S = 3


class TestError(Exception):
    pass


def free_port():
    with socket.socket() as peer:
        peer.bind(('127.0.0.1', 0))
        return peer.getsockname()[1]


def tls_context(certs):
    context = ssl.create_default_context(ssl.Purpose.SERVER_AUTH,
                                         cafile=str(certs / 'hub/ca.pem'))
    context.minimum_version = ssl.TLSVersion.TLSv1_3
    context.maximum_version = ssl.TLSVersion.TLSv1_3
    context.load_cert_chain(str(certs / 'gate1/chain.pem'),
                            str(certs / 'gate1/key.pem'))
    return context


def start_hub(binary, tickets, certs, port, log):
    env = {key: value for key, value in os.environ.items()
           if not key.startswith('GATEPOST_')}
    env.update(GATEPOST_TLS_CA=str(certs / 'hub/ca.pem'),
               GATEPOST_TLS_CERT=str(certs / 'hub/chain.pem'),
               GATEPOST_TLS_KEY=str(certs / 'hub/key.pem'))
    hub = subprocess.Popen([binary, str(tickets), str(port), 'pool'], env=env,
                           stdout=subprocess.PIPE, stderr=log)
    try:
        deadline = time.monotonic() + STARTUP_TIMEOUT_S
        line_bytes = bytearray()
        while not line_bytes.endswith(b'\n'):
            if not select.select([hub.stdout], [], [], remaining(deadline))[0]:
                raise TestError('hub startup timed out')
            byte = os.read(hub.stdout.fileno(), 1)
            if not byte:
                raise TestError(f'hub exited before startup line: {hub.poll()}')
            line_bytes.extend(byte)
            if len(line_bytes) > 200:
                raise TestError('hub startup line is too long')
        line = line_bytes.decode('ascii', errors='replace').strip()
        match = re.fullmatch(r'listening=127\.0\.0\.1:(\d+) mode=pool '
                             r'workers=(\d+) queue=(\d+)', line)
        if not match or int(match[1]) != port or int(match[2]) != 8:
            raise TestError(f'unexpected hub startup line: {line!r}')
        if hub.poll() is not None:
            raise TestError(f'hub exited at startup: {hub.returncode}')
        return hub, int(match[2])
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


def remaining(deadline):
    left = deadline - time.monotonic()
    if left <= 0:
        raise TimeoutError('gate deadline expired')
    return left


def exact(peer, size, deadline):
    data = bytearray()
    while len(data) < size:
        peer.settimeout(remaining(deadline))
        block = peer.recv(size - len(data))
        if not block:
            raise TestError('legitimate gate connection closed before HELLO reply')
        data.extend(block)
    return bytes(data)


def serve_gate(context, port, bound):
    started = time.monotonic()
    deadline = started + bound
    try:
        raw = socket.create_connection(('127.0.0.1', port), timeout=remaining(deadline))
        with raw:
            raw.settimeout(remaining(deadline))
            with context.wrap_socket(raw, server_hostname='hub.venue.lan') as peer:
                if peer.version() != 'TLSv1.3':
                    raise TestError('legitimate gate did not negotiate TLS 1.3')
                request = HEADER.pack(b'GTP1', 2, 7, 0, 5, 1) + b'gate1'
                peer.settimeout(remaining(deadline))
                peer.sendall(request)
                magic, version, kind, flags, length, number = HEADER.unpack(
                    exact(peer, HEADER.size, deadline))
                body = exact(peer, length, deadline)
                if (magic, version, kind, flags, number, body) != (
                        b'GTP1', 2, 8, 0, 1, b'OK'):
                    raise TestError('legitimate gate received an invalid HELLO reply')
        return True, time.monotonic() - started
    except TimeoutError:
        return False, time.monotonic() - started


def run_case(name, binary, tickets, certs, context, directory):
    port = free_port()
    held = []
    with (directory / f'{name}.log').open('wb') as log:
        hub, workers = start_hub(binary, tickets, certs, port, log)
        try:
            for _ in range(workers):
                raw = socket.create_connection(('127.0.0.1', port),
                                               timeout=SOCKET_TIMEOUT_S)
                held.append(raw)
                if name == 'after_handshake':
                    raw.settimeout(SOCKET_TIMEOUT_S)
                    held[-1] = context.wrap_socket(raw, server_hostname='hub.venue.lan')
                    if held[-1].version() != 'TLSv1.3':
                        raise TestError('held connection did not negotiate TLS 1.3')
            bound = (HANDSHAKE_LIMIT_S + HANDSHAKE_MARGIN_S if name == 'tcp_only'
                     else REQUEST_LIMIT_S + REQUEST_MARGIN_S)
            served, waited = serve_gate(context, port, bound)
            if hub.poll() is not None:
                raise TestError(f'hub exited during {name}: {hub.returncode}')
            print(f'case={name} held={len(held)} workers={workers} '
                  f'served={"yes" if served else "no"} waited_s={waited:.1f} '
                  f'limit_s={bound}', flush=True)
            return served
        finally:
            for peer in held:
                peer.close()
            stop_hub(hub)


def main():
    if len(sys.argv) != 2:
        raise TestError('usage: test_gate_port_deadlines.py GATE-HUB')
    binary = os.path.abspath(sys.argv[1])
    with tempfile.TemporaryDirectory() as temporary:
        directory = Path(temporary)
        certs = directory / 'certs'
        subprocess.run(['sh', str(SOURCE / 'lab/device-certs.sh'), str(certs)],
                       check=True, capture_output=True, timeout=10)
        tickets = directory / 'tickets.txt'
        tickets.write_text('GP-000000000001\n')
        context = tls_context(certs)
        results = [run_case(name, binary, tickets, certs, context, directory)
                   for name in ('tcp_only', 'after_handshake')]
    if results == [False, False]:
        print('result: idle connections held every worker in 2 of 2 cases')
        return 1
    if results == [True, True]:
        print('result: the gate was served in 2 of 2 cases')
        return 0
    return 1


if __name__ == '__main__':
    try:
        sys.exit(main())
    except Exception as error:
        print(f'error: {error}', flush=True)
        sys.exit(2)
