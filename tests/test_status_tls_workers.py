#!/usr/bin/env python3
"""Show that stalled TLS readers must not block other gates or a full work queue."""

import errno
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


HUB = sys.argv[1]
STATUS = b'GET /status HTTP/1.1\r\nHost: hub.venue.lan\r\n\r\n'
TICKETS = b'GET /tickets HTTP/1.1\r\nHost: hub.venue.lan\r\n\r\n'
METRICS = b'GET /metrics HTTP/1.1\r\nHost: 127.0.0.1:8081\r\n\r\n'
ADDRESS = ('127.0.0.1', 8444)


def tls_context(certs, device):
    context = ssl.create_default_context(ssl.Purpose.SERVER_AUTH,
                                         cafile=str(certs / 'hub/ca.pem'))
    context.load_cert_chain(str(certs / device / 'chain.pem'),
                            str(certs / device / 'key.pem'))
    return context


def remaining(deadline):
    left = deadline - time.monotonic()
    if left <= 0:
        raise TimeoutError
    return left


def tls_status(context, timeout=5):
    """Time connect, handshake, request and first reply with one deadline."""
    started = time.monotonic()
    deadline = started + timeout
    try:
        raw = socket.create_connection(ADDRESS, timeout=remaining(deadline))
        with context.wrap_socket(raw, server_hostname='hub.venue.lan',
                                 do_handshake_on_connect=False) as peer:
            peer.settimeout(remaining(deadline))
            peer.do_handshake()
            peer.settimeout(remaining(deadline))
            peer.sendall(STATUS)
            head = bytearray()
            while b'\r\n' not in head and len(head) < 1024:
                peer.settimeout(remaining(deadline))
                block = peer.recv(64)
                if not block:
                    break
                head.extend(block)
            line = bytes(head).split(b'\r\n', 1)[0]
    except (OSError, ssl.SSLError, TimeoutError):
        line = b''
    return line, time.monotonic() - started


def wait_for_status(context, case):
    deadline = time.monotonic() + 15
    while (left := deadline - time.monotonic()) > 0:
        line, _ = tls_status(context, min(1, left))
        if line == b'HTTP/1.1 200 OK':
            return
        time.sleep(min(.05, max(0, deadline - time.monotonic())))
    print(f'setup error: 8444 did not recover before case {case}', flush=True)
    raise SystemExit(2)


def baseline(context):
    line, waited = tls_status(context)
    if line != b'HTTP/1.1 200 OK':
        raise RuntimeError(f'baseline /status failed: {line!r}')
    print(f'baseline: 8444 /status {waited:.3f} s', flush=True)


def status_result(context, count):
    line, waited = tls_status(context)
    description = 'one client' if count == 1 else 'three clients'
    if line == b'HTTP/1.1 200 OK' and waited <= .3:
        print(f'result: ok 8444 answered within 300 ms while {description} stopped reading',
              flush=True)
        return True
    value = f'waited {waited:.1f} s' if line else 'got no reply within 5 s'
    print(f'result: 8444 /status {value} behind {description} that stopped reading',
          flush=True)
    return False


def stalled_socket(context):
    raw = socket.socket()
    raw.settimeout(8)
    raw.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4096)
    raw.connect(ADDRESS)
    try:
        peer = context.wrap_socket(raw, server_hostname='hub.venue.lan')
        peer.sendall(TICKETS)
        return peer
    except BaseException:
        raw.close()
        raise


class StalledReaders:
    def __init__(self, context, count):
        self.context = context
        self.count = count
        self.stop = threading.Event()
        self.lock = threading.Lock()
        self.sent = []
        self.peers = []
        self.threads = [threading.Thread(target=self.run, daemon=True) for _ in range(count)]

    def run(self):
        raw = socket.socket()
        raw.settimeout(8)
        raw.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4096)
        with self.lock:
            self.peers.append(raw)
        peer = raw
        try:
            raw.connect(ADDRESS)
            peer = self.context.wrap_socket(raw, server_hostname='hub.venue.lan',
                                            do_handshake_on_connect=False)
            with self.lock:
                self.peers.remove(raw)
                self.peers.append(peer)
            peer.do_handshake()
            peer.sendall(TICKETS)
            with self.lock:
                self.sent.append(time.monotonic())
            self.stop.wait(12)
        except (OSError, ssl.SSLError):
            pass
        finally:
            with self.lock:
                if peer in self.peers:
                    self.peers.remove(peer)
            peer.close()

    def start(self):
        for thread in self.threads:
            thread.start()
        deadline = time.monotonic() + 1
        while time.monotonic() < deadline:
            with self.lock:
                sent = len(self.sent)
            if sent == self.count:
                break
            time.sleep(.01)
        with self.lock:
            sent = len(self.sent)
        print(f'stalled readers sending: {sent} of {self.count}', flush=True)

    def sending(self):
        with self.lock:
            return len(self.sent)

    def close(self):
        self.stop.set()
        with self.lock:
            for peer in self.peers:
                peer.close()
        deadline = time.monotonic() + 8.5
        for thread in self.threads:
            thread.join(timeout=max(0, deadline - time.monotonic()))


def queue_connections():
    """Start all connects without waiting for a full kernel backlog to drain."""
    peers = []
    for _ in range(16):
        peer = socket.socket()
        peer.setblocking(False)
        error = peer.connect_ex(ADDRESS)
        if error not in (0, errno.EINPROGRESS, errno.EWOULDBLOCK, errno.EALREADY):
            peer.close()
            raise OSError(error, os.strerror(error))
        peers.append(peer)
    deadline = time.monotonic() + .5
    while (left := deadline - time.monotonic()) > 0:
        _, writable, _ = select.select([], peers, [], min(.05, left))
        if len(writable) == len(peers):
            break
    return peers


def extra_connection_closed():
    deadline = time.monotonic() + 1
    try:
        with socket.create_connection(ADDRESS, timeout=remaining(deadline)) as peer:
            peer.settimeout(remaining(deadline))
            return peer.recv(1) == b'' and time.monotonic() <= deadline
    except (ConnectionResetError, BrokenPipeError):
        return time.monotonic() <= deadline
    except (OSError, TimeoutError):
        return False


def plain_metrics():
    deadline = time.monotonic() + 5
    with socket.create_connection(('127.0.0.1', 8081), timeout=remaining(deadline)) as peer:
        peer.settimeout(remaining(deadline))
        peer.sendall(METRICS)
        response = bytearray()
        while True:
            peer.settimeout(remaining(deadline))
            block = peer.recv(65536)
            if not block:
                break
            response.extend(block)
    head, _, body = bytes(response).partition(b'\r\n\r\n')
    if not head.startswith(b'HTTP/1.1 200 OK'):
        raise RuntimeError(f'/metrics failed: {head[:80]!r}')
    return body


def run():
    failures = 0
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        certs = root / 'certs'
        subprocess.run(['sh', str(Path(__file__).resolve().parents[1] / 'lab/device-certs.sh'),
                        str(certs)], check=True, capture_output=True, timeout=15)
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
            reserved.bind(('127.0.0.1', 0))
            port = reserved.getsockname()[1]
        hub = subprocess.Popen([HUB, str(tickets), str(port), 'pool'], env=environment,
                               stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        log = []
        logger = threading.Thread(target=lambda: log.extend(iter(hub.stderr.readline, b'')),
                                  daemon=True)
        logger.start()
        gate1 = tls_context(certs, 'gate1')
        gate2 = tls_context(certs, 'gate2')
        try:
            if not select.select([hub.stdout], [], [], 5)[0]:
                raise RuntimeError('hub startup timed out')
            if not hub.stdout.readline().startswith(b'listening='):
                raise RuntimeError('hub did not start')

            wait_for_status(gate2, 1)
            baseline(gate2)
            stalled = stalled_socket(gate1)
            try:
                time.sleep(.5)
                failures += not status_result(gate2, 1)
            finally:
                stalled.close()

            wait_for_status(gate2, 2)
            baseline(gate2)
            readers = StalledReaders(gate1, 3)
            try:
                readers.start()
                failures += not status_result(gate2, 3)
            finally:
                readers.close()

            wait_for_status(gate2, 3)
            baseline(gate2)
            readers = StalledReaders(gate1, 4)
            queued = []
            timeouts = lambda: sum(b'event=status_client state=timeout' in line for line in list(log))
            try:
                released_before = timeouts()
                readers.start()
                queued = queue_connections()
                closed = extra_connection_closed()
                # Only an extra connection that was not closed needs this check: four workers held
                # the four readers, and one released early may have taken a queued connection and
                # made room for it. A hub that serves one connection at a time never gets all four
                # requests within the first second.
                if not closed and readers.sending() == 4 and timeouts() != released_before:
                    print('setup error: a stalled reader was released before the extra connection '
                          'was judged', flush=True)
                    raise SystemExit(2)
                if closed:
                    print('result: ok connection beyond the queue closed at once', flush=True)
                else:
                    print('result: connection beyond the queue was not closed within 1 s', flush=True)
                    failures += 1
            finally:
                for peer in queued:
                    peer.close()
                readers.close()
            wait_for_status(gate2, 4)
            body = plain_metrics()
            counts = re.findall(rb'gatepost_status_queue_full_total\{listener="status"\} (\d+)',
                                body)
            if counts and int(counts[0]) >= 1:
                print('result: ok queue-full refusals counted', flush=True)
            else:
                print('result: queue-full refusals not counted', flush=True)
                failures += 1
        finally:
            if hub.poll() is None:
                hub.terminate()
            try:
                hub.wait(timeout=5)
            except subprocess.TimeoutExpired:
                hub.kill()
                hub.wait(timeout=5)
            logger.join(timeout=2)
            for line in log:
                if b'event=status_client' in line or b'event=status_queue' in line:
                    print(re.sub(rb'^time=\d+ ', b'', line).decode(errors='replace').rstrip(),
                          flush=True)
    return int(failures != 0)


if __name__ == '__main__':
    sys.exit(run())
