#!/usr/bin/env python3
"""Exercise gate list heartbeats, compatibility, and the bounded metric table."""
import atexit
import hashlib
import http.client
import os
from pathlib import Path
import select
import signal
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

GATED, HUB = sys.argv[1:]
STATUS = ('127.0.0.1', 8081)
SYNC_OUTPUT = Path('/tmp/gatepost-season.txt')


def clean_sync_files():
    for path in SYNC_OUTPUT.parent.glob(SYNC_OUTPUT.name + '*'):
        path.unlink(missing_ok=True)


class SeasonHandler(BaseHTTPRequestHandler):
    body = b''

    def log_message(self, *_):
        pass

    def do_GET(self):
        if self.path != '/season.txt':
            self.send_error(404)
            return
        body = self.body
        etag = '"' + hashlib.sha256(body).hexdigest() + '"'
        matching = self.headers.get('If-None-Match') == etag
        if matching:
            self.send_response(304)
        else:
            self.send_response(200)
        self.send_header('ETag', etag)
        if not matching:
            self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        if not matching:
            self.wfile.write(body)


def list_etag():
    peer = http.client.HTTPConnection(*STATUS, timeout=2)
    try:
        peer.request('GET', '/tickets')
        answer = peer.getresponse()
        answer.read()
        return answer.getheader('ETag')
    finally:
        peer.close()


def free_port():
    with socket.socket() as peer:
        peer.bind(('127.0.0.1', 0))
        return peer.getsockname()[1]


def exact(peer, count):
    data = b''
    while len(data) < count:
        block = peer.recv(count - len(data))
        assert block, f'framed reply ended with {count - len(data)} bytes missing'
        data += block
    return data


def receive(peer):
    header = exact(peer, 16)
    assert header[:4] == b'GTP1', f'bad frame magic: {header!r}'
    version, kind, reserved, length, number = struct.unpack('!BBHII', header[4:])
    assert reserved == 0 and length <= 4096, f'bad frame header: {header!r}'
    return version, kind, number, exact(peer, length)


def send(peer, version, kind, number, payload=b''):
    peer.sendall(b'GTP1' + struct.pack('!BBHII', version, kind, 0, len(payload), number) + payload)


def rpc(peer, version, kind, number, payload=b''):
    send(peer, version, kind, number, payload)
    answer = receive(peer)
    assert answer[0] == version and answer[2] == number, f'wrong reply header: {answer!r}'
    return answer[1], answer[3]


def raw_gate(port, gate_id, version=2, payload=b''):
    with socket.create_connection(('127.0.0.1', port), timeout=2) as peer:
        peer.settimeout(2)
        kind, body = rpc(peer, version, 7, 1, gate_id.encode())
        assert (kind, body) == (8, b'OK'), f'HELLO failed for {gate_id}: {(kind, body)!r}'
        kind, body = rpc(peer, version, 5, 2, payload)
        assert kind == 6 and body.startswith(b'scans='), f'CONFIG failed for {gate_id}: {(kind, body)!r}'
        kind, body = rpc(peer, version, 5, 3, payload)
        assert kind == 6 and body.startswith(b'scans='), f'connection closed after CONFIG for {gate_id}'


def metrics():
    with socket.create_connection(STATUS, timeout=2) as peer:
        peer.settimeout(2)
        peer.sendall(b'GET /metrics HTTP/1.1\r\nHost: hub.venue.lan\r\n\r\n')
        body = bytearray()
        while block := peer.recv(65536):
            body.extend(block)
    header, data = bytes(body).split(b'\r\n\r\n', 1)
    assert header.startswith(b'HTTP/1.1 200'), f'metrics HTTP failure: {header[:120]!r}'
    return data.decode()


def value(data, gate, status):
    line = f'gatepost_gate_list_status{{gate="{gate}",status="{status}"}} '
    matches = [entry[len(line):] for entry in data.splitlines() if entry.startswith(line)]
    assert len(matches) == 1, f'missing or duplicate {status} series for {gate}'
    return int(matches[0])


def has_status(data, gate, status):
    line = f'gatepost_gate_list_status{{gate="{gate}",status="{status}"}} 1'
    return line in data.splitlines()


def age(data, gate):
    line = f'gatepost_gate_list_confirmed_age_seconds{{gate="{gate}"}} '
    matches = [entry[len(line):] for entry in data.splitlines() if entry.startswith(line)]
    assert len(matches) <= 1, f'duplicate confirmation age for {gate}'
    return float(matches[0]) if matches else None


def until(check, timeout, message):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if check():
            return
        time.sleep(.2)
    raise AssertionError(message)


def start_hub(source, port, sync=False):
    env = dict(os.environ, GATEPOST_STATUS='1')
    if sync:
        env.update(GATEPOST_SYNC='1', GATEPOST_DC_HOST='127.0.0.1')
    else:
        env.pop('GATEPOST_SYNC', None)
        env.pop('GATEPOST_DC_HOST', None)
    hub = subprocess.Popen([HUB, str(source), str(port), 'pool'], env=env,
                           stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    until(lambda: hub.poll() is None and status_ready(), 4, 'hub status listener did not start')
    return hub


def status_ready():
    try:
        with socket.create_connection(STATUS, timeout=.1):
            return True
    except OSError:
        return False


def fake_hub(listener, stop, seen, scans):
    listener.settimeout(.2)
    while not stop.is_set():
        try:
            peer, _ = listener.accept()
        except socket.timeout:
            continue
        except OSError:
            break
        with peer:
            peer.settimeout(1)
            try:
                while not stop.is_set():
                    version, kind, number, payload = receive(peer)
                    if kind == 7:
                        reply_kind, body = 8, b'OK'
                    elif kind == 5:
                        seen.append(payload)
                        reply_kind, body = (127, b'CONFIG payload must be empty') if payload else (6, b'scans=0 tickets=0')
                    elif kind == 3:
                        scans.append(payload)
                        reply_kind, body = 4, b'ACCEPT'
                    else:
                        reply_kind, body = 127, b'unknown'
                    send(peer, version, reply_kind, number, body)
            except (OSError, AssertionError):
                pass


with tempfile.TemporaryDirectory() as directory:
    atexit.register(clean_sync_files)
    clean_sync_files()
    root = Path(directory)
    source = root / 'hub.txt'
    source.write_text('GP-000000000001\n')
    SeasonHandler.body = source.read_bytes()
    server = ThreadingHTTPServer(('127.0.0.1', 8080), SeasonHandler)
    server_thread = threading.Thread(target=server.serve_forever, daemon=True)
    server_thread.start()
    gate_file = root / 'gate.txt'
    gate_file.write_text('GP-999999999999\n')
    port = free_port()
    hub = start_hub(source, port, sync=True)
    gate = None
    try:
        gate = subprocess.Popen([GATED, '--hub', f'127.0.0.1:{port}', '--gate-id', 'fresh',
                                 str(gate_file)], stdin=subprocess.PIPE, stdout=subprocess.DEVNULL,
                                stderr=subprocess.PIPE,
                                env=dict(os.environ, GATEPOST_OFFLINE_FILE=str(root / 'gate.offline')))
        until(lambda: has_status(metrics(), 'fresh', 'current'), 6,
              'fresh gate did not report the installed hub list')
        assert age(metrics(), 'fresh') is not None and age(metrics(), 'fresh') < 25, \
            'fresh gate confirmation age is absent or too old'
        preinstalled = root / 'preinstalled.txt'
        preinstalled.write_bytes(source.read_bytes())
        (root / 'preinstalled.txt.etag').write_text(
            f'"{hashlib.sha256(preinstalled.read_bytes()).hexdigest()}"\n')
        other = subprocess.Popen([GATED, '--hub', f'127.0.0.1:{port}', '--gate-id', 'preinstalled',
                                  str(preinstalled)], stdin=subprocess.PIPE, stdout=subprocess.DEVNULL,
                                 stderr=subprocess.PIPE,
                                 env=dict(os.environ, GATEPOST_OFFLINE_FILE=str(root / 'pre.offline')))
        try:
            until(lambda: has_status(metrics(), 'preinstalled', 'current'), 6,
                  'a matching 304 did not confirm the preinstalled list')
            assert age(metrics(), 'preinstalled') is not None and age(metrics(), 'preinstalled') < 25, \
                'preinstalled list has no recent confirmation age after 304'
            counts = [line for line in metrics().splitlines() if line.startswith(
                'gatepost_http_requests_total{route="tickets",status="304"} ')]
            assert len(counts) == 1 and int(counts[0].split()[-1]) >= 1, \
                'hub did not serve a 304 for the preinstalled list'
        finally:
            other.terminate()
            other.communicate(timeout=5)
        # Keep the gate from fetching the new list before the stale metric is read.
        os.kill(gate.pid, signal.SIGSTOP)
        try:
            SeasonHandler.body = b'GP-000000000002\n'
            next_etag = '"' + hashlib.sha256(SeasonHandler.body).hexdigest() + '"'
            until(lambda: list_etag() == next_etag, 30,
                  'hub did not install the changed data-centre list within 30 seconds')
            data = metrics()
            state = Path(f'/proc/{gate.pid}/stat').read_text().rsplit(')', 1)[1].split()[0]
            if state != 'T':
                print(f'setup error: fresh gate is not stopped (state {state})')
                sys.exit(2)
            assert value(data, 'fresh', 'stale') == 1, 'gate did not become stale after hub list changed'
        finally:
            if gate.poll() is None:
                os.kill(gate.pid, signal.SIGCONT)
        until(lambda: has_status(metrics(), 'fresh', 'current'), 25,
              'gate did not fetch the changed list within 25 seconds')
        assert age(metrics(), 'fresh') is not None and age(metrics(), 'fresh') < 25, \
            'confirmation age was not refreshed after the new list was installed'

        with socket.create_connection(('127.0.0.1', port), timeout=2) as peer:
            peer.settimeout(2)
            kind, body = rpc(peer, 2, 3, 1, b'GP-999999999999')
            assert (kind, body) == (4, b'REJECT'), \
                f'unidentified SCAN reply changed: {(kind, body)!r}'
            version = hashlib.sha256(SeasonHandler.body).hexdigest().encode()
            kind, body = rpc(peer, 2, 5, 2, b'list=' + version)
            assert kind == 6 and body.startswith(b'scans='), \
                f'unidentified CONFIG reply changed: {(kind, body)!r}'
            kind, body = rpc(peer, 2, 5, 3, b'list=xyz')
            assert kind == 6 and body.startswith(b'scans='), \
                f'unidentified invalid CONFIG reply changed: {(kind, body)!r}'
        data = metrics()
        assert not any(line.startswith('gatepost_gate_list_status{gate="unknown",')
                       for line in data.splitlines()), \
            'unidentified connection acquired list status series'
        assert age(data, 'unknown') is None, \
            'unidentified connection acquired a confirmation age'
        scans = [line for line in data.splitlines() if line.startswith(
            'gatepost_scans_total{gate="unknown",result="reject_unknown"} ')]
        assert len(scans) == 1 and int(scans[0].split()[-1]) >= 1, \
            'unidentified scan was not counted under unknown'

        for version in (2, 1):
            name = f'oldframe{version}'
            raw_gate(port, name, version)
            data = metrics()
            assert value(data, name, 'unknown') == 1 and age(data, name) is None, \
                f'empty CONFIG from version {version} should have unknown list state'
        with socket.create_connection(('127.0.0.1', port), timeout=2) as peer:
            peer.sendall(b'STATS oldline\n')
            assert peer.recv(128).startswith(b'scans='), 'text-line STATS failed'
        data = metrics()
        assert value(data, 'oldline', 'unknown') == 1 and age(data, 'oldline') is None, \
            'text-line gate should have unknown list state'
        raw_gate(port, 'invalid', payload=b'list=xyz')
        data = metrics()
        assert value(data, 'invalid', 'unknown') == 1 and age(data, 'invalid') is None, \
            'invalid CONFIG should leave an unknown list state without age'
        for name, payload in (
            ('upperhex', b'list=' + b'A' * 64),
            ('oldage', b'list=' + b'a' * 64 + b' confirmed_age=31536001'),
            ('trailing', b'list=' + b'a' * 64 + b' extra'),
        ):
            raw_gate(port, name, payload=payload)
            assert value(metrics(), name, 'unknown') == 1, \
                f'malformed list payload was accepted for {name}'
        raw_gate(port, 'no_list', payload=b'list=none')
        data = metrics()
        assert value(data, 'no_list', 'stale') == 1 and age(data, 'no_list') is None, \
            'list=none should be stale without a confirmation age'
    finally:
        if gate:
            gate.terminate()
            gate.communicate(timeout=5)
        hub.terminate()
        _, logs = hub.communicate(timeout=5)
        server.shutdown()
        server.server_close()
        server_thread.join(timeout=2)
        clean_sync_files()
    assert logs.count(b'event=gate_list state=invalid gate=invalid') == 1, \
        f'invalid CONFIG warning should appear once for two requests: {logs!r}'
    assert b'event=gate_list state=invalid gate=unknown' not in logs, \
        'unidentified CONFIG emitted a gate list warning'

    with socket.socket() as listener:
        listener.bind(('127.0.0.1', 0))
        listener.listen(4)
        stop = threading.Event()
        seen = []
        scans = []
        worker = threading.Thread(target=fake_hub, args=(listener, stop, seen, scans), daemon=True)
        worker.start()
        gate_file.write_text('GP-999999999999\n')
        installed = hashlib.sha256(gate_file.read_bytes()).hexdigest()
        (root / 'gate.txt.etag').write_text(f'"{installed}"\n')
        gate = subprocess.Popen([GATED, '--hub', f'127.0.0.1:{listener.getsockname()[1]}',
                                 '--gate-id', 'legacy', str(gate_file)], stdin=subprocess.PIPE,
                                stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                env=dict(os.environ,
                                         GATEPOST_TICKETS_URL=f'http://127.0.0.1:{free_port()}/tickets',
                                         GATEPOST_OFFLINE_FILE=str(root / 'legacy.offline')))
        try:
            until(lambda: len(seen) >= 6, 6, 'legacy hub did not receive several CONFIG requests')
            gate.stdin.write(b'GP-999999999999\n')
            gate.stdin.flush()
            until(lambda: b'GP-999999999999' in scans, 6, 'legacy hub did not receive the scan')
            ready, _, _ = select.select([gate.stdout], [], [], 6)
            assert ready and gate.stdout.readline() == b'ACCEPT\n', \
                'legacy gate did not finish the accepted scan'
        finally:
            gate.terminate()
            _, logs = gate.communicate(timeout=5)
            stop.set()
            listener.close()
            worker.join(timeout=2)
        assert sum(bool(payload) for payload in seen) >= 3 and seen.count(b'') >= 3, \
            f'gate did not retry empty CONFIG on each legacy heartbeat: {seen!r}'
        assert all(payload == f'list={installed}'.encode() for payload in seen if payload), \
            f'verified startup list should be reported without confirmation age: {seen!r}'
        assert b'event=hub_link gate=legacy state=online' in logs, 'legacy hub link did not become online'
        assert b'event=hub_link gate=legacy state=offline' not in logs, 'legacy hub link became offline'
        assert logs.count(b'event=hub_config state=legacy_hub') == 1, \
            f'legacy hub warning should appear once: {logs!r}'

    source.write_text('GP-000000000003\n')
    port = free_port()
    hub = start_hub(source, port)
    try:
        version = hashlib.sha256(source.read_bytes()).hexdigest().encode()
        names = ['gate0', 'unknown'] + [f'gate{i}' for i in range(1, 63)]
        assert len(names) == 64 and len(set(names)) == 64
        for name in names:
            raw_gate(port, name, payload=b'list=' + version)
        before = metrics()
        assert value(before, 'gate0', 'current') == 1, 'first gate lost its current list state'
        raw_gate(port, 'gate64', payload=b'list=' + b'b' * 64)
        after = metrics()
        assert value(after, 'gate0', 'current') == 1, 'overflow gate changed the first gate list state'
        assert 'gatepost_gate_list_status{gate="gate64"' not in after, \
            'overflow gate unexpectedly acquired a list status series'
    finally:
        hub.terminate()
        hub.communicate(timeout=5)
