#!/usr/bin/env python3
"""Exercise the three venue TLS listeners with accepted and refused identities."""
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

HUB = sys.argv[1]
ROOT = Path(__file__).resolve().parents[1]
HEADER = struct.Struct('!4sBBHII')
TICKETS = b'GP-000000000001\nGP-000000000002\n'


def free_port():
    with socket.socket() as peer:
        peer.bind(('127.0.0.1', 0))
        return peer.getsockname()[1]


def until_log(path, start, needle, process, timeout=5):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        found = path.read_bytes()[start:]
        if needle in found:
            return found
        assert process.poll() is None, f'process exited before {needle!r}'
        time.sleep(.02)
    raise AssertionError(f'no new {needle!r} in {path.read_bytes()[start:]!r}')


def connect(certs, device, port, hostname):
    context = ssl.create_default_context(ssl.Purpose.SERVER_AUTH,
                                         cafile=str(certs / 'hub/ca.pem'))
    if device:
        context.load_cert_chain(str(certs / device / 'chain.pem'),
                                str(certs / device / 'key.pem'))
    # A TCP refusal is a test failure, never evidence of TLS identity rejection.
    raw = socket.create_connection(('127.0.0.1', port), timeout=3)
    raw.settimeout(3)
    try:
        return context.wrap_socket(raw, server_hostname=hostname)
    except BaseException:
        raw.close()
        raise


def frame(kind, payload=b'', number=1):
    return HEADER.pack(b'GTP1', 2, kind, 0, len(payload), number) + payload


def exact(peer, count):
    result = b''
    while len(result) < count:
        block = peer.recv(count - len(result))
        assert block, 'frame ended before its declared length'
        result += block
    return result


def reply(peer, number):
    magic, version, kind, flags, length, received = HEADER.unpack(exact(peer, 16))
    assert (magic, version, flags, received) == (b'GTP1', 2, 0, number)
    return kind, exact(peer, length)


def http(peer, path):
    peer.sendall(f'GET {path} HTTP/1.1\r\nHost: '
                 f'{"hub.venue.lan" if path == "/tickets" else "api.elsworne.example"}'
                 '\r\nConnection: close\r\n\r\n'.encode())
    response = bytearray()
    while block := peer.recv(65536):
        response.extend(block)
    head, separator, body = bytes(response).partition(b'\r\n\r\n')
    assert separator and head.startswith(b'HTTP/1.1 '), response[:80]
    return head.split(b'\r\n', 1)[0], body


def expect_alert(action, specific=None, allow_close=False):
    try:
        result = action()
    except ssl.SSLError as error:
        reason = str(error).upper()
        if allow_close and isinstance(error, ssl.SSLEOFError):
            return 'closed'
        assert 'ALERT' in reason, f'no TLS alert: {error}'
        if specific:
            assert specific in reason, f'wrong TLS alert: {error}'
        return reason
    if allow_close and result == b'':
        return 'closed'
    raise AssertionError('no TLS alert; EOF or empty response is not a refusal')


def print_case(device, certificate, port, result):
    print(f'device={device} certificate={certificate} port={port} result={result}', flush=True)


with tempfile.TemporaryDirectory() as directory:
    temporary = Path(directory)
    certs = temporary / 'certs'
    subprocess.run(['sh', str(ROOT / 'lab/device-certs.sh'), str(certs)],
                   check=True, capture_output=True, timeout=30)
    tickets = temporary / 'tickets.txt'
    tickets.write_bytes(TICKETS)
    data = temporary / 'tickets.gpb'
    data.write_bytes(b'venue binary list\n')
    for _ in range(20):
        hub_port, stub_plain, stub_tls = free_port(), free_port(), free_port()
        if len({hub_port, stub_plain, stub_tls, 8444}) == 4:
            break
    else:
        raise AssertionError('could not reserve distinct local ports')
    hub_log = temporary / 'hub.log'
    stub_log = temporary / 'stub.log'
    env = {key: value for key, value in os.environ.items()
           if not key.startswith('GATEPOST_')}
    env.update(GATEPOST_TLS_CA=str(certs / 'hub/ca.pem'),
               GATEPOST_TLS_CERT=str(certs / 'hub/chain.pem'),
               GATEPOST_TLS_KEY=str(certs / 'hub/key.pem'),
               GATEPOST_STATUS='1')
    with hub_log.open('wb') as hub_output, stub_log.open('wb') as stub_output:
        hub = subprocess.Popen([HUB, str(tickets), str(hub_port), 'pool'],
                               env=env, stdout=subprocess.PIPE, stderr=hub_output)
        stub = subprocess.Popen([sys.executable, str(ROOT / 'lab/stub.py'),
                                 '--data', str(data), '--plain-port', str(stub_plain),
                                 '--tls-port', str(stub_tls), '--credentials-dir',
                                 str(certs / 'dc')], stdout=subprocess.DEVNULL,
                                stderr=stub_output)
        try:
            assert select.select([hub.stdout], [], [], 5)[0], 'hub startup timed out'
            assert hub.stdout.readline().startswith(b'listening='), 'hub did not listen'
            until_log(hub_log, 0, b'event=ticket_listener port=8444 state=tls', hub)
            deadline = time.monotonic() + 5
            while True:
                assert stub.poll() is None, 'stub exited during startup'
                try:
                    with socket.create_connection(('127.0.0.1', stub_tls), timeout=.2):
                        break
                except ConnectionRefusedError:
                    assert time.monotonic() < deadline, 'stub TLS listener timed out'
                    time.sleep(.02)

            start = hub_log.stat().st_size
            with connect(certs, 'gate1', hub_port, 'hub.venue.lan') as peer:
                assert peer.version() == 'TLSv1.3'
                peer.sendall(frame(7, b'gate1'))
                assert reply(peer, 1) == (8, b'OK')
                peer.sendall(frame(5, number=2))
                kind, body = reply(peer, 2)
                assert kind == 6 and body.startswith(b'scans='), (kind, body)
            until_log(hub_log, start, b'event=connection_open', hub)
            print_case('gate1', 'gate1', hub_port, 'HELLO=OK CONFIG=scans server=connection_open')

            start = hub_log.stat().st_size
            with connect(certs, 'gate1', hub_port, 'hub.venue.lan') as peer:
                # The handshake completed, so the hub is listening; it must close without a reply.
                assert peer.version() == 'TLSv1.3'
                peer.sendall(frame(7, b'gate2'))
                assert peer.recv(1) == b'', 'hub answered a HELLO that does not match the certificate'
            until_log(hub_log, start, b'event=tls_identity state=hello_mismatch gate=gate1', hub)
            print_case('gate2', 'gate1', hub_port, 'no reply, closed server=hello_mismatch')

            start = hub_log.stat().st_size
            def anonymous_hub():
                with connect(certs, None, hub_port, 'hub.venue.lan') as peer:
                    peer.sendall(frame(7, b'gate1'))
                    peer.recv(16)
            expect_alert(anonymous_hub)
            until_log(hub_log, start,
                      b'event=tls_handshake state=failed reason=no_certificate peer=127.0.0.1\n',
                      hub)
            print_case('anonymous', 'none', hub_port, 'TLS_alert no_frame server=handshake_failed')

            with connect(certs, 'gate1', 8444, 'hub.venue.lan') as peer:
                assert peer.version() == 'TLSv1.3'
                status, body = http(peer, '/tickets')
            assert status == b'HTTP/1.1 200 OK' and body == TICKETS, (status, body)
            # The status listener has no per-request log. Its /metrics counter
            # supplies server-side evidence that it served the successful GET.
            with connect(certs, 'gate1', 8444, 'hub.venue.lan') as peer:
                peer.sendall(b'GET /metrics HTTP/1.1\r\nHost: hub.venue.lan\r\n'
                             b'Connection: close\r\n\r\n')
                metrics = bytearray()
                while block := peer.recv(65536):
                    metrics.extend(block)
            assert b'gatepost_http_requests_total{route="tickets",status="200"} 1' in metrics
            print_case('gate1', 'gate1', 8444, 'HTTP=200 body=list server=tickets_200')

            for device in ('dc', None):
                start = hub_log.stat().st_size
                def refused_status():
                    with connect(certs, device, 8444, 'hub.venue.lan') as peer:
                        peer.sendall(b'GET /tickets HTTP/1.1\r\nHost: hub.venue.lan\r\n\r\n')
                        return peer.recv(16)
                outcome = expect_alert(refused_status, allow_close=True)
                reason = b'certificate_invalid' if device == 'dc' else b'no_certificate'
                until_log(hub_log, start,
                          b'event=status_client state=handshake_failed reason=' + reason +
                          b' peer=127.0.0.1\n', hub)
                print_case(device or 'anonymous', device or 'none', 8444,
                           f'{outcome if outcome == "closed" else "TLS_alert"} '
                           'no_HTTP server=handshake_failed')

            with connect(certs, 'hub', stub_tls, 'api.elsworne.example') as peer:
                assert peer.version() == 'TLSv1.3'
                status, body = http(peer, '/tickets.gpb')
            assert status == b'HTTP/1.1 200 OK' and body == data.read_bytes()
            until_log(stub_log, 0, b'"GET /tickets.gpb HTTP/1.1" 200', stub)
            print_case('hub', 'hub', stub_tls, 'HTTP=200 server=200')

            start = stub_log.stat().st_size
            with connect(certs, 'gate1', stub_tls, 'api.elsworne.example') as peer:
                status, _ = http(peer, '/tickets.gpb')
            assert status.startswith(b'HTTP/1.1 403 '), status
            until_log(stub_log, start, b'"GET /tickets.gpb HTTP/1.1" 403', stub)
            print_case('gate1', 'gate1', stub_tls, 'HTTP=403 server=403')

            def anonymous_stub():
                with connect(certs, None, stub_tls, 'api.elsworne.example') as peer:
                    peer.sendall(b'GET /tickets.gpb HTTP/1.1\r\n'
                                 b'Host: api.elsworne.example\r\n\r\n')
                    peer.recv(16)
            expect_alert(anonymous_stub, 'CERTIFICATE_REQUIRED')
            assert b'"GET /tickets.gpb HTTP/1.1" 200' in stub_log.read_bytes()
            print_case('anonymous', 'none', stub_tls,
                       'TLS_alert=certificate_required server=prior_200_same_stub')
        finally:
            for process in (stub, hub):
                process.terminate()
                try:
                    process.communicate(timeout=5)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.communicate(timeout=5)
