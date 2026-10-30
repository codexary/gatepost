#!/usr/bin/env python3
"""One status client that stalls cannot hold the hub's HTTP listener for long.

Three clients each hold a connection while another client asks for /status:
a silent client sends nothing; a stalled reader asks for the ticket list and reads nothing;
a slow reader takes what has arrived every 1.5 seconds, so each send by the hub completes
within two seconds. The hub must cut the first two after the two-second step and the third at the
ten-second connection deadline, while /status must answer with each one still held. A client that
then reads the whole list must still get all of it: the deadlines must not cut a normal download.
"""
import os
from pathlib import Path
import re
import select
import socket
import ssl
import subprocess
import sys
import tempfile
import threading
import time

HUB_TEST, HUB = sys.argv[1:]
STATUS = b'GET /status HTTP/1.1\r\nHost: hub.venue.lan\r\n\r\n'
TICKETS = b'GET /tickets HTTP/1.1\r\nHost: hub.venue.lan\r\n\r\n'


def status_reply(timeout):
    """Ask for /status; return (first line, seconds waited), or (None, seconds) on no reply."""
    started = time.monotonic()
    try:
        with socket.create_connection(('127.0.0.1', 8081), timeout=timeout) as peer:
            peer.sendall(STATUS)
            head = peer.recv(64)
    except socket.timeout:
        return None, time.monotonic() - started
    return head.split(b'\r\n')[0].decode(), time.monotonic() - started


def small_window_client():
    peer = socket.socket()
    peer.settimeout(15)
    peer.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4096)
    peer.connect(('127.0.0.1', 8081))
    return peer


def read_slowly(peer, stop):
    """Every 1.5 seconds take what has arrived (at most one receive buffer), so each send by the
    hub completes within two seconds while the whole list would take more than a minute."""
    while not stop.wait(1.5):
        try:
            if not peer.recv(1 << 20, socket.MSG_DONTWAIT):
                return
        except BlockingIOError:
            continue
        except OSError:
            return


with tempfile.TemporaryDirectory() as directory:
    tickets = Path(directory) / 'tickets.txt'
    # About 16 MB, far more than the hub's send buffer and the client's receive buffer hold.
    tickets.write_text(''.join(f'GP-{number:012d}\n' for number in range(1, 1_000_001)))
    environment = os.environ.copy()
    environment['GATEPOST_STATUS'] = '1'
    with socket.socket() as reserved:
        reserved.settimeout(5)
        reserved.bind(('127.0.0.1', 0))
        port = reserved.getsockname()[1]
    hub = subprocess.Popen([HUB_TEST, str(tickets), str(port), 'pool'], env=environment,
                           stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    failures = []
    try:
        assert select.select([hub.stdout], [], [], 5)[0], 'hub startup timed out'
        assert hub.stdout.readline().startswith(b'listening=')
        for _ in range(100):
            line, _ = status_reply(1)
            if line:
                break
            time.sleep(.05)
        assert line == 'HTTP/1.1 200 OK', line

        silent = socket.create_connection(('127.0.0.1', 8081), timeout=15)
        time.sleep(.2)
        line, waited = status_reply(5)
        print(f'silent_client status={line} waited_s={waited:.1f}')
        if line != 'HTTP/1.1 200 OK' or waited > 3:
            failures.append('a silent client held the listener')
        silent.close()

        stalled = small_window_client()
        stalled.sendall(TICKETS)
        time.sleep(.5)
        line, waited = status_reply(8)
        print(f'stalled_reader status={line} waited_s={waited:.1f}')
        # A partial write is progress and starts a new two-second step. A kernel that takes part
        # of the blocked send lets this reader hold the listener for two steps, not one.
        if line != 'HTTP/1.1 200 OK' or waited > 5:
            failures.append('a client that stopped reading held the listener')
        stalled.close()

        slow = socket.socket()
        slow.settimeout(15)
        # A fixed buffer keeps the window, and so what each round can take, the same on every kernel.
        slow.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 131072)
        slow.connect(('127.0.0.1', 8081))
        slow.sendall(TICKETS)
        stop = threading.Event()
        reader = threading.Thread(target=read_slowly, args=(slow, stop))
        reader.start()
        time.sleep(.5)
        line, waited = status_reply(15)
        print(f'slow_reader status={line} waited_s={waited:.1f}')
        # The slow reader connected 0.5 seconds before the request, so its ten seconds end
        # about 9.5 seconds into the wait.
        if line != 'HTTP/1.1 200 OK' or not 8 <= waited <= 11:
            failures.append('a slow reader was not cut at the connection deadline')
        stop.set()
        reader.join()
        slow.close()

        started = time.monotonic()
        with socket.create_connection(('127.0.0.1', 8081), timeout=10) as normal:
            normal.sendall(TICKETS)
            response = bytearray()
            while block := normal.recv(1 << 20):
                response.extend(block)
        head, _, body = bytes(response).partition(b'\r\n\r\n')
        length = int(re.search(rb'Content-Length: (\d+)', head).group(1))
        first = head.split(b'\r\n')[0].decode()
        print(f'normal_client status={first} content_length={length} received={len(body)} '
              f'seconds={time.monotonic() - started:.1f}')
        if first != 'HTTP/1.1 200 OK' or length != tickets.stat().st_size or len(body) != length:
            failures.append('a normal download did not get the whole list')
    finally:
        hub.terminate()
        _, log = hub.communicate(timeout=5)
    held = [int(ms) for ms in re.findall(rb'event=status_client state=timeout .*held_ms=(\d+)', log)]
    print(f'hub_timeout_events={len(held)} held_s=' + ','.join(f'{ms / 1000:.1f}' for ms in held))
    if len(held) != 3 or not 9.5 <= held[-1] / 1000 <= 10.5:
        failures.append(f'expected 3 status_client timeouts, the last at 10 s, saw {held}')
    assert not failures, failures


def tls_context(certs, device='gate1'):
    context = ssl.create_default_context(ssl.Purpose.SERVER_AUTH,
                                         cafile=str(certs / 'hub/ca.pem'))
    if device:
        context.load_cert_chain(str(certs / device / 'chain.pem'),
                                str(certs / device / 'key.pem'))
    return context


def tls_client(context, timeout=15, window=None):
    peer = socket.socket()
    peer.settimeout(timeout)
    if window:
        peer.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, window)
    peer.connect(('127.0.0.1', 8444))
    try:
        return context.wrap_socket(peer, server_hostname='hub.venue.lan')
    except BaseException:
        peer.close()
        raise


def tls_request(context, request, timeout=15):
    with tls_client(context, timeout) as peer:
        peer.sendall(request)
        response = bytearray()
        while block := peer.recv(1 << 20):
            response.extend(block)
    return bytes(response).partition(b'\r\n\r\n')


def plain_request(request):
    with socket.create_connection(('127.0.0.1', 8081), timeout=5) as peer:
        peer.sendall(request)
        response = bytearray()
        while block := peer.recv(1 << 20):
            response.extend(block)
    return bytes(response).partition(b'\r\n\r\n')


def tls_status(context, timeout):
    started = time.monotonic()
    try:
        head, _, _ = tls_request(context, STATUS, timeout)
    except (socket.timeout, TimeoutError):
        return None, time.monotonic() - started
    return head.split(b'\r\n')[0].decode(), time.monotonic() - started


def read_slowly_tls(peer, stop):
    peer.settimeout(.1)
    while not stop.wait(1.5):
        taken = 0
        while taken < 1 << 20:
            try:
                block = peer.recv(65536)
                if not block:
                    return
                taken += len(block)
            except socket.timeout:
                break
            except (OSError, ssl.SSLError):
                return


with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    certs = root / 'certs'
    subprocess.run(['sh', str(Path(__file__).resolve().parents[1] / 'lab/device-certs.sh'),
                    str(certs)], check=True, capture_output=True)
    tickets = root / 'tickets.txt'
    tickets.write_text(''.join(f'GP-{number:012d}\n' for number in range(1, 1_000_001)))
    environment = {name: value for name, value in os.environ.items()
                   if not name.startswith('GATEPOST_')}
    environment.update(GATEPOST_STATUS='1',
                       GATEPOST_STATUS_HOSTS='hub.venue.lan,127.0.0.1:8081,10.77.20.10:8444',
                       GATEPOST_TLS_CA=str(certs / 'hub/ca.pem'),
                       GATEPOST_TLS_CERT=str(certs / 'hub/chain.pem'),
                       GATEPOST_TLS_KEY=str(certs / 'hub/key.pem'))
    with socket.socket() as reserved:
        reserved.settimeout(5)
        reserved.bind(('127.0.0.1', 0))
        port = reserved.getsockname()[1]
    hub = subprocess.Popen([HUB, str(tickets), str(port), 'pool'], env=environment,
                           stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    log_lines = []
    def collect_log():
        for entry in iter(hub.stderr.readline, b''):
            log_lines.append(entry)

    logger = threading.Thread(target=collect_log, daemon=True)
    logger.start()
    gate = tls_context(certs)
    try:
        assert select.select([hub.stdout], [], [], 5)[0], 'TLS hub startup timed out'
        assert hub.stdout.readline().startswith(b'listening=')
        for _ in range(100):
            try:
                line, _ = tls_status(gate, 1)
            except (ConnectionRefusedError, OSError):
                line = None
            if line:
                break
            time.sleep(.05)
        assert line == 'HTTP/1.1 200 OK', line

        head, _, body = plain_request(TICKETS)
        assert head.startswith(b'HTTP/1.1 404 Not Found') and body == b'not found\n'
        assert b'GP-' not in body
        head, _, _ = plain_request(STATUS)
        assert head.startswith(b'HTTP/1.1 200 OK')
        head, _, body = plain_request(b'GET /metrics HTTP/1.1\r\n'
                                      b'Host: 127.0.0.1:8081\r\n\r\n')
        assert head.startswith(b'HTTP/1.1 200 OK')
        assert b'gatepost_http_requests_total{route="tickets",status="404"} 1' in body

        head, _, body = tls_request(gate, TICKETS)
        assert head.startswith(b'HTTP/1.1 200 OK') and body == tickets.read_bytes()
        etag = re.search(rb'ETag: ("[a-f0-9]+")', head).group(1)
        head, _, body = tls_request(gate, b'GET /metrics HTTP/1.1\r\n'
                                          b'Host: hub.venue.lan:8444\r\n\r\n')
        assert head.startswith(b'HTTP/1.1 200 OK') and b'gatepost_' in body
        head, _, body = tls_request(gate, TICKETS[:-4] + b'\r\nIf-None-Match: ' + etag + b'\r\n\r\n')
        assert head.startswith(b'HTTP/1.1 304 Not Modified') and not body
        head, _, body = tls_request(gate, TICKETS[:-4] + b'\r\nRange: bytes=10-\r\n\r\n')
        assert head.startswith(b'HTTP/1.1 206 Partial Content') and body == tickets.read_bytes()[10:]
        head, _, _ = tls_request(gate, b'GET /tickets HTTP/1.1\r\n'
                                      b'Host: 10.77.20.10:8444\r\n\r\n')
        assert head.startswith(b'HTTP/1.1 400 Bad Request')

        # Each client is cut by the hub before the next starts, so the three timeout
        # logs stay in order and held[0], held[1], held[2] keep their meaning.
        silent = socket.create_connection(('127.0.0.1', 8444), timeout=15)
        time.sleep(.2)
        line, waited = tls_status(gate, 5)
        print(f'tls_silent_client status={line} waited_s={waited:.1f}')
        assert line == 'HTTP/1.1 200 OK' and waited <= 1
        silent.settimeout(5)
        try:
            assert silent.recv(1) == b''
        except ConnectionResetError:
            pass
        silent.close()

        stalled_started = time.monotonic()
        stalled = tls_client(gate, window=4096)
        stalled.sendall(TICKETS)
        time.sleep(.5)
        line, waited = tls_status(gate, 12)
        print(f'tls_stalled_reader status={line} waited_s={waited:.1f}')
        assert line == 'HTTP/1.1 200 OK' and waited <= 1
        while time.monotonic() - stalled_started <= 10.5:
            if sum(b'event=status_client state=timeout' in item for item in list(log_lines)) >= 2:
                break
            time.sleep(.02)
        else:
            assert False, 'stalled reader was not cut by the hub'
        stalled.close()

        slow_started = time.monotonic()
        slow = tls_client(gate, window=262144)
        slow.sendall(TICKETS)
        stop = threading.Event()
        reader = threading.Thread(target=read_slowly_tls, args=(slow, stop))
        reader.start()
        time.sleep(.5)
        line, waited = tls_status(gate, 15)
        print(f'tls_slow_reader status={line} waited_s={waited:.1f}')
        assert line == 'HTTP/1.1 200 OK' and waited <= 1
        # The hub's close comes after the data still in its send buffer, so the reader may see
        # end of file seconds after the cut; the hub's own timeout line marks the cut.
        while time.monotonic() - slow_started <= 15:
            if sum(b'event=status_client state=timeout' in item for item in list(log_lines)) >= 3:
                break
            time.sleep(.02)
        else:
            assert False, 'slow reader was not cut by the hub within 15 s'
        stop.set()
        reader.join(timeout=2)
        slow.close()

        for device in (None, 'dc'):
            try:
                with tls_client(tls_context(certs, device), timeout=5) as peer:
                    peer.sendall(TICKETS)
                    reply = peer.recv(64)
            except (OSError, ssl.SSLError):
                reply = b''
            assert not reply.startswith(b'HTTP/'), (device, reply)
        # With four workers both refused handshakes can still be logging when their clients see the
        # refusal, so asking for status once more no longer proves anything: wait for both lines.
        logged_started = time.monotonic()
        while time.monotonic() - logged_started <= 5:
            if sum(b'event=status_client state=handshake_failed' in item for item in list(log_lines)) >= 2:
                break
            time.sleep(.02)
        else:
            assert False, 'refused handshakes were not logged within 5 s'
    finally:
        hub.terminate()
        hub.wait(timeout=5)
        logger.join(timeout=2)
        log = b''.join(log_lines)
    held = [int(ms) for ms in re.findall(rb'event=status_client state=timeout .*held_ms=(\d+)', log)]
    failed = re.findall(rb'level=WARN event=status_client state=handshake_failed[^\n]*\n', log)
    listener = re.findall(rb'level=INFO event=ticket_listener port=8444 state=tls', log)
    print(f'tls_timeout_events={len(held)} tls_held_s=' +
          ','.join(f'{ms / 1000:.1f}' for ms in held) +
          f' tls_handshake_failures={len(failed)}')
    assert (len(held) == 3 and held[0] <= 3000 and held[1] < 9000 and
            9500 <= held[2] <= 10500), held
    # The silent client timed out before its handshake: that is a timeout, not a refusal.
    # With four workers either refusal may be logged first, so the order is not checked.
    assert sorted(failed) == sorted([
        b'level=WARN event=status_client state=handshake_failed '
        b'reason=no_certificate peer=127.0.0.1\n',
        b'level=WARN event=status_client state=handshake_failed '
        b'reason=certificate_invalid peer=127.0.0.1\n',
    ]), failed
    assert len(listener) == 1, listener
