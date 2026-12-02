#!/usr/bin/env python3
"""Device TLS, certificate identity binding, and fail-closed startup."""
import hashlib
import hmac
from concurrent.futures import ThreadPoolExecutor
import itertools
import os
from pathlib import Path
import select
import socket
import ssl
import struct
import subprocess
import sys
import tempfile
import threading
import time
import unittest

HUB, HUB_TEST = map(os.path.abspath, sys.argv[1:])
sys.argv[1:] = []
SOURCE = Path(__file__).resolve().parents[1]
HEADER = struct.Struct('!4sBBHII')
VARIABLES = ('GATEPOST_TLS_CA', 'GATEPOST_TLS_CERT', 'GATEPOST_TLS_KEY')
LEGACY = 'GP-000000000001'
SIGNATURE = 'a1b2c3d4' * 16
SIGNED = f'GP1|season1|event7|ticket42|A1|{SIGNATURE}'
REPORT_ID = 'fedcba98765432100123456789abcdef'


def exact(peer, count):
    result = b''
    while len(result) < count:
        part = peer.recv(count - len(result))
        if not part:
            raise AssertionError('truncated reply')
        result += part
    return result


def frame(kind, payload, number=1):
    payload = payload.encode('ascii')
    return HEADER.pack(b'GTP1', 2, kind, 0, len(payload), number) + payload


class HubTLS(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        directory = tempfile.TemporaryDirectory()
        cls.addClassCleanup(directory.cleanup)
        cls.certs = Path(directory.name) / 'certs'
        cls.foreign = Path(directory.name) / 'foreign'
        for root in (cls.certs, cls.foreign):
            subprocess.run(['sh', str(SOURCE / 'lab/device-certs.sh'), str(root)],
                           check=True, capture_output=True)
        # Sign additional clientAuth leaves with the same CA to isolate URI checks.
        for name, san in (
                ('bad-character', 'URI:urn:elsworne:gatepost:gate:bad_gate'),
                ('empty-id', 'URI:urn:elsworne:gatepost:gate:'),
                ('long-id', 'URI:urn:elsworne:gatepost:gate:' + 'g' * 64),
                ('no-uri', 'DNS:gate1'),
                ('ambiguous', 'URI:urn:elsworne:gatepost:gate:gate1,'
                              'URI:urn:elsworne:gatepost:gate:gate2'),
                ('boundary', 'URI:urn:elsworne:gatepost:gate:' + 'g' * 63)):
            leaf = cls.certs / name
            leaf.mkdir()
            key = cls.certs / 'gate1/key.pem'
            (leaf / 'key.pem').write_bytes(key.read_bytes())
            extension = leaf / 'extensions'
            extension.write_text('basicConstraints=critical,CA:FALSE\n'
                                 'keyUsage=critical,digitalSignature\n'
                                 'extendedKeyUsage=clientAuth\nsubjectAltName=' + san + '\n')
            subprocess.run(['openssl', 'req', '-new', '-key', str(key), '-subj', '/CN=gate1',
                            '-out', str(leaf / 'request')], check=True, capture_output=True)
            subprocess.run(['openssl', 'x509', '-req', '-in', str(leaf / 'request'),
                            '-CA', str(cls.certs / 'issuer/venue.crt'),
                            '-CAkey', str(cls.certs / 'issuer/venue.key'), '-set_serial', '100',
                            '-days', '1', '-extfile', str(extension),
                            '-out', str(leaf / 'chain.pem')], check=True, capture_output=True)
            with (leaf / 'chain.pem').open('ab') as chain:
                chain.write((cls.certs / 'issuer/venue.crt').read_bytes())

    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.tickets = self.root / 'tickets.txt'
        self.tickets.write_text(LEGACY + '\n' + SIGNED + '\n')
        self.reports = self.root / 'reports'
        self.keys = self.root / 'keys'
        (self.keys / 'hub').mkdir(parents=True)
        self.mac_keys = {gate: os.urandom(32) for gate in ('gate1', 'gate2')}
        for gate, key in self.mac_keys.items():
            key_file = self.keys / 'hub' / (gate + '.hex')
            key_file.write_text(key.hex() + '\n')
            key_file.chmod(0o600)
        self.macs = []
        self.hub = None
        self.logs = b''
        self.addCleanup(self.stop)

    def environment(self, tls=True, mac=True):
        env = {name: value for name, value in os.environ.items()
               if not name.startswith('GATEPOST_')}
        env['GATEPOST_REPORT_FILE'] = str(self.reports)
        if mac:
            env['GATEPOST_MAC_KEY_DIR'] = str(self.keys)
        if tls:
            env.update(zip(VARIABLES, (str(self.certs / 'hub' / name)
                                      for name in ('ca.pem', 'chain.pem', 'key.pem'))))
        return env

    def launch(self, env, mode='pool', binary=HUB):
        with socket.socket() as listener:
            listener.bind(('127.0.0.1', 0))
            self.port = listener.getsockname()[1]
        self.hub = subprocess.Popen([binary, str(self.tickets), str(self.port), mode], env=env,
                                    stdout=subprocess.PIPE, stderr=subprocess.PIPE)

    def start(self, tls=True, mac=True, mode='pool'):
        self.launch(self.environment(tls, mac), mode, HUB if tls else HUB_TEST)
        self.assertTrue(select.select([self.hub.stdout], [], [], 5)[0], 'hub startup timed out')
        self.assertTrue(self.hub.stdout.readline().startswith(b'listening='))

    def stop(self):
        if self.hub is not None:
            self.hub.terminate()
            _, errors = self.hub.communicate(timeout=5)
            self.logs += errors
            self.hub = None

    def connect(self, name='gate1', root=None, maximum=None, suppress_ragged_eofs=True):
        context = ssl.create_default_context(ssl.Purpose.SERVER_AUTH,
                                             cafile=str(self.certs / 'hub/ca.pem'))
        if name:
            device = (root or self.certs) / name
            context.load_cert_chain(str(device / 'chain.pem'), str(device / 'key.pem'))
        if maximum:
            context.maximum_version = maximum
        peer = socket.create_connection(('127.0.0.1', self.port), timeout=3)
        try:
            return context.wrap_socket(peer, server_hostname='hub.venue.lan',
                                       suppress_ragged_eofs=suppress_ragged_eofs)
        except BaseException:
            peer.close()
            raise

    def rpc(self, peer, kind, payload, number=1):
        peer.sendall(frame(kind, payload, number))
        magic, version, kind, flags, length, received = HEADER.unpack(exact(peer, 16))
        self.assertEqual((magic, version, flags, received), (b'GTP1', 2, 0, number))
        return kind, exact(peer, length)

    def scan(self, gate='gate1', barcode=SIGNED):
        mac = hmac.new(self.mac_keys[gate], f'GS1|{gate}|1|{barcode}'.encode(),
                       hashlib.sha256).hexdigest()
        self.macs.append(mac)
        return f'{gate}|1|{mac}|{barcode}'

    def report(self, gate='gate1', barcode=SIGNED):
        mac = hmac.new(self.mac_keys[gate], f'GR1|{gate}|{REPORT_ID}|{barcode}'.encode(),
                       hashlib.sha256).hexdigest()
        self.macs.append(mac)
        return f'{REPORT_ID} {gate} {barcode} {mac}'

    def wait_for_log(self, needle, timeout=5):
        # The TLS alert reaches the client before the hub thread logs the
        # failure, so wait for the line instead of stopping the hub at once.
        deadline = time.monotonic() + timeout
        descriptor = self.hub.stderr.fileno()
        while needle not in self.logs:
            remaining = deadline - time.monotonic()
            self.assertGreater(remaining, 0, f'no {needle.decode()} log line')
            if select.select([descriptor], [], [], remaining)[0]:
                part = os.read(descriptor, 65536)
                self.assertTrue(part, 'hub closed its log before ' + needle.decode())
                self.logs += part

    def diagnostics(self, event):
        self.stop()
        for secret in (SIGNED, SIGNATURE, *self.macs,
                       *(key.hex() for key in self.mac_keys.values())):
            self.assertNotIn(secret.encode(), self.logs)
        self.assertNotIn(b'PRIVATE KEY', self.logs)
        return [dict(item.split('=', 1) for item in line.decode().split())
                for line in self.logs.splitlines() if f'event={event} '.encode() in line]

    def assert_handshake_refused(self, **options):
        try:
            with self.connect(**options) as peer:
                # TLS 1.3 may deliver the client's certificate alert on the first read.
                peer.sendall(frame(7, 'gate1'))
                self.assertEqual(peer.recv(1), b'')
        except (ssl.SSLError, ConnectionResetError, BrokenPipeError):
            pass
        reason = ('no_certificate' if options.get('name', 'gate1') is None else
                  'certificate_untrusted' if options.get('root') else
                  'protocol' if options.get('maximum') else 'certificate_invalid')
        self.wait_for_log(f'event=tls_handshake state=failed reason={reason} '
                          'peer=127.0.0.1\n'.encode())
        lines = self.diagnostics('tls_handshake')
        self.assertEqual(len(lines), 1)
        self.assertEqual({key: value for key, value in lines[0].items() if key != 'time'},
                         {'level': 'WARN', 'event': 'tls_handshake', 'state': 'failed',
                          'reason': reason, 'peer': '127.0.0.1'})
        self.assertEqual(len(self.logs.splitlines()), 2)  # listener mode, then failure

    def assert_idle_handshake_expires(self, dribble=False):
        self.start()
        if dribble:
            context = ssl.create_default_context(
                ssl.Purpose.SERVER_AUTH, cafile=str(self.certs / 'hub/ca.pem'))
            device = self.certs / 'gate1'
            context.load_cert_chain(str(device / 'chain.pem'), str(device / 'key.pem'))
            outgoing = ssl.MemoryBIO()
            client = context.wrap_bio(ssl.MemoryBIO(), outgoing,
                                      server_hostname='hub.venue.lan')
            with self.assertRaises(ssl.SSLWantReadError):
                client.do_handshake()
            hello = outgoing.read()
            self.assertGreater(len(hello), 20)
        with socket.create_connection(('127.0.0.1', self.port), timeout=3) as peer:
            peer.settimeout(3)
            started = time.monotonic()
            stopped = threading.Event()
            sender = None
            if dribble:
                def send_slowly():
                    for byte in hello:
                        try:
                            peer.sendall(bytes((byte,)))
                        except OSError:
                            return
                        if stopped.wait(0.2):
                            return

                sender = threading.Thread(target=send_slowly, daemon=True)
                sender.start()
            try:
                time.sleep(max(0, started + 0.5 - time.monotonic()))
                peer.settimeout(0.1)
                with self.assertRaises(socket.timeout):
                    peer.recv(1)
                peer.settimeout(max(0.1, started + 3 - time.monotonic()))
                try:
                    self.assertEqual(peer.recv(1), b'')
                except ConnectionResetError:
                    pass
                self.assertLess(time.monotonic() - started, 3)
            finally:
                stopped.set()
                if sender:
                    sender.join(timeout=1)
        self.wait_for_log(b'event=tls_handshake state=timeout peer=127.0.0.1\n')

    def test_silent_handshake_deadline(self):
        self.assert_idle_handshake_expires()

    def test_slow_client_hello_total_deadline(self):
        self.assert_idle_handshake_expires(dribble=True)

    def test_handshake_failure_concurrency_and_metrics(self):
        env = self.environment()
        env['GATEPOST_STATUS'] = '1'
        self.launch(env)
        self.assertTrue(select.select([self.hub.stdout], [], [], 5)[0])
        self.assertTrue(self.hub.stdout.readline().startswith(b'listening='))
        self.wait_for_log(b'event=ticket_listener port=8444 state=tls\n')

        def refuse(port):
            context = ssl.create_default_context(cafile=str(self.certs / 'hub/ca.pem'))
            try:
                with socket.create_connection(('127.0.0.1', port), timeout=5) as raw:
                    with context.wrap_socket(raw, server_hostname='hub.venue.lan') as peer:
                        peer.recv(1)
            except (OSError, ssl.SSLError):
                pass

        with ThreadPoolExecutor(max_workers=32) as workers:
            list(workers.map(refuse, [self.port] * 16 + [8444] * 16))

        def counts():
            with socket.create_connection(('127.0.0.1', 8081), timeout=3) as peer:
                peer.sendall(b'GET /metrics HTTP/1.1\r\nHost: 127.0.0.1:8081\r\n'
                             b'Connection: close\r\n\r\n')
                body = b''
                while chunk := peer.recv(65536):
                    body += chunk
            return [body.count(f'gatepost_tls_handshake_failures_total{{listener="{name}",'
                               'reason="no_certificate"} 16\n'.encode())
                    for name in ('gate', 'status')]

        deadline = time.monotonic() + 5
        while counts() != [1, 1] and time.monotonic() < deadline:
            time.sleep(.05)
        self.assertEqual(counts(), [1, 1])
        self.stop()
        self.assertEqual(self.logs.count(b'event=tls_handshake state=failed '
                                         b'reason=no_certificate peer=127.0.0.1\n'), 1)
        self.assertEqual(self.logs.count(b'event=status_client state=handshake_failed '
                                         b'reason=no_certificate peer=127.0.0.1\n'), 1)

    def test_handshake_failure_peer_eviction(self):
        self.start()
        context = ssl.create_default_context(cafile=str(self.certs / 'hub/ca.pem'))

        def refuse(source):
            with socket.socket() as raw:
                raw.settimeout(3)
                raw.bind((source, 0))
                raw.connect(('127.0.0.1', self.port))
                try:
                    with context.wrap_socket(raw, server_hostname='hub.venue.lan') as peer:
                        peer.recv(1)
                except (OSError, ssl.SSLError):
                    pass

        for number in range(1, 66):
            source = f'127.0.0.{number}'
            refuse(source)
            self.wait_for_log(f'reason=no_certificate peer={source}\n'.encode())
        refuse('127.0.0.1')
        line = b'event=tls_handshake state=failed reason=no_certificate peer=127.0.0.1\n'
        deadline = time.monotonic() + 5
        while self.logs.count(line) < 2:
            remaining = deadline - time.monotonic()
            self.assertGreater(remaining, 0)
            if select.select([self.hub.stderr], [], [], remaining)[0]:
                self.logs += os.read(self.hub.stderr.fileno(), 65536)
        refuse('127.0.0.65')
        self.stop()
        self.assertEqual(self.logs.count(line), 2)
        self.assertEqual(self.logs.count(b'reason=no_certificate peer=127.0.0.65\n'), 1)

    def test_idle_after_handshake_deadline(self):
        self.start()
        with self.connect() as peer:
            peer.settimeout(15)
            started = time.monotonic()
            self.assertEqual(peer.recv(1), b'')
            self.assertLess(time.monotonic() - started, 15)

    def test_valid_gate_and_scan(self):
        for mode in ('pool', 'per-connection'):
            with self.subTest(mode=mode):
                self.logs = b''
                self.start(mode=mode)
                with self.connect() as peer:
                    self.assertEqual(peer.version(), 'TLSv1.3')
                    self.assertEqual(self.rpc(peer, 7, 'gate1'), (8, b'OK'))
                    self.assertIsNotNone(peer.session)
                    self.assertFalse(peer.session.has_ticket)
                    payload = self.scan()
                    self.assertEqual(self.rpc(peer, 3, payload, 2), (4, b'ACCEPT'))
                    self.assertEqual(self.rpc(peer, 3, payload, 2), (4, b'ACCEPT'))
                    self.assertEqual(self.rpc(peer, 3, payload, 3), (4, b'REJECT'))
                modes = self.diagnostics('gate_listener')
                self.assertEqual([line['state'] for line in modes], ['tls'])

    def test_client_close_notify(self):
        for mode in ('pool', 'per-connection'):
            with self.subTest(mode=mode):
                self.start(mode=mode)
                try:
                    with self.connect(suppress_ragged_eofs=False) as peer:
                        self.assertEqual(self.rpc(peer, 7, 'gate1'), (8, b'OK'))
                        with peer.unwrap() as plain:
                            self.assertEqual(plain.recv(1), b'')
                finally:
                    self.stop()

    def test_client_certificate_required(self):
        self.start()
        self.assert_handshake_refused(name=None)

    def test_server_only_certificate_refused(self):
        self.start()
        self.assert_handshake_refused(name='dc')

    def test_wrong_ca_refused(self):
        self.start()
        self.assert_handshake_refused(root=self.foreign)

    def test_bad_uri_refused(self):
        for name in ('hub', 'bad-character', 'empty-id', 'long-id', 'no-uri', 'ambiguous'):
            with self.subTest(name=name):
                self.logs = b''
                self.start()
                self.assert_handshake_refused(name=name)

    def test_gate_id_boundary(self):
        self.start()
        with self.connect(name='boundary') as peer:
            self.assertEqual(self.rpc(peer, 7, 'g' * 63), (8, b'OK'))

    def test_tls12_refused(self):
        self.start()
        self.assert_handshake_refused(maximum=ssl.TLSVersion.TLSv1_2)

    def test_first_frame_identity(self):
        for kind, payload in ((7, 'gate2'), (7, 'gate1\0'), (5, '')):
            with self.subTest(kind=kind, payload=payload):
                self.logs = b''
                self.start()
                with self.connect(suppress_ragged_eofs=False) as peer:
                    peer.sendall(frame(kind, payload))
                    self.assertEqual(peer.recv(1), b'')
                lines = self.diagnostics('tls_identity')
                self.assertEqual(len(lines), 1)
                self.assertEqual((lines[0]['level'], lines[0]['state'], lines[0]['gate']),
                                 ('WARN', 'hello_mismatch', 'gate1'))

    def test_gate_mismatch_refusals(self):
        self.start()
        with self.connect() as peer:
            self.assertEqual(self.rpc(peer, 7, 'gate1'), (8, b'OK'))
            for number, barcode in enumerate((SIGNED, LEGACY, 'malformed'), 3):
                self.assertEqual(self.rpc(peer, 3, self.scan('gate2', barcode), number)[0], 127)
                self.assertEqual(self.rpc(peer, 9, self.report('gate2', barcode), number)[0], 127)
            self.assertFalse(self.reports.exists())
            self.assertEqual(self.rpc(peer, 3, self.scan(), 6), (4, b'ACCEPT'))
            self.assertEqual(self.rpc(peer, 9, self.report(), 7), (10, b'RECORDED'))
        for event in ('scan', 'report'):
            lines = [line for line in self.diagnostics(event) if line.get('result') == 'ERROR']
            self.assertEqual(len(lines), 3)
            for line, field, value in zip(lines, ('ticket', 'ticket', 'length'),
                                          ('ticket42', LEGACY, str(len('malformed')))):
                self.assertEqual((line['level'], line['gate'], line['reason'], line[field]),
                                 ('WARN', 'gate1', 'gate_mismatch', value))
                self.assertRegex(line['decision_us'], r'^\d+$')

    def test_identity_without_mac_keys(self):
        self.start(mac=False)
        with self.connect() as peer:
            self.assertEqual(self.rpc(peer, 7, 'gate1'), (8, b'OK'))
            self.assertEqual(self.rpc(peer, 3, self.scan('gate2'), 2)[0], 127)
            self.assertEqual(self.rpc(peer, 9, f'{REPORT_ID} gate2 {SIGNED}', 3)[0], 127)
            self.assertEqual(self.rpc(peer, 3, SIGNED, 4), (4, b'ACCEPT'))
        for event in ('scan', 'report'):
            self.assertEqual(self.diagnostics(event)[0]['reason'], 'gate_mismatch')

    def test_tls_skips_line_protocol(self):
        self.start(mac=False)
        with self.connect() as peer:
            peer.sendall(f'SCAN gate1 {LEGACY}\n'.encode())
            self.assertEqual(peer.recv(1), b'')
        self.assertEqual(self.diagnostics('protocol_probe'), [])
        self.assertEqual(self.diagnostics('legacy_protocol'), [])
        self.assertEqual(self.diagnostics('scan'), [])

    def assert_startup_failure(self, env, reason):
        self.launch(env)
        output, errors = self.hub.communicate(timeout=5)
        self.assertNotEqual(self.hub.returncode, 0)
        self.hub = None
        self.assertEqual(output, b'')
        self.assertRegex(errors.decode(),
                         r'^time=\d+ level=ERROR event=startup state=failed reason=' +
                         reason + r'\n$')

    def test_invalid_tls_server_name_refuses_startup(self):
        env = self.environment()
        env['GATEPOST_TLS_SERVER_NAME'] = 'hub..venue.lan'
        self.assert_startup_failure(env, 'invalid_tls_server_name')

    def test_ticket_listener_accepts_only_configured_hub_name(self):
        env = self.environment()
        env.update(GATEPOST_STATUS='1',
                   GATEPOST_STATUS_HOSTS='hub.venue.lan,10.77.20.10:8444',
                   GATEPOST_TLS_SERVER_NAME='api.elsworne.example',
                   GATEPOST_TLS_CERT=str(self.certs / 'dc/chain.pem'),
                   GATEPOST_TLS_KEY=str(self.certs / 'dc/key.pem'))
        self.launch(env)
        self.assertTrue(select.select([self.hub.stdout], [], [], 5)[0], 'hub startup timed out')
        self.assertTrue(self.hub.stdout.readline().startswith(b'listening='))
        self.wait_for_log(b'event=ticket_listener port=8444 state=tls\n')
        context = ssl.create_default_context(cafile=str(self.certs / 'gate1/ca.pem'))
        context.load_cert_chain(str(self.certs / 'gate1/chain.pem'),
                                str(self.certs / 'gate1/key.pem'))
        for host, status in (('api.elsworne.example', b'200'),
                             ('api.elsworne.example:8444', b'200'),
                             ('hub.venue.lan:8444', b'400'),
                             ('10.77.20.10:8444', b'400')):
            with self.subTest(host=host):
                with socket.create_connection(('127.0.0.1', 8444), timeout=2) as raw:
                    with context.wrap_socket(raw, server_hostname='api.elsworne.example') as peer:
                        peer.settimeout(2)
                        peer.sendall(f'GET /status HTTP/1.1\r\nHost: {host}\r\n\r\n'.encode())
                        self.assertTrue(peer.recv(128).startswith(b'HTTP/1.1 ' + status))

    def test_partial_configuration(self):
        full = self.environment()
        for count in (1, 2):
            for present in itertools.combinations(VARIABLES, count):
                with self.subTest(present=present):
                    env = {name: value for name, value in full.items()
                           if name not in VARIABLES or name in present}
                    self.assert_startup_failure(env, 'tls_incomplete')

    def test_unreadable_configuration(self):
        for name in VARIABLES:
            for path in (str(self.root / 'missing'), str(self.root), ''):
                with self.subTest(name=name, path=path):
                    env = self.environment()
                    env[name] = path
                    self.assert_startup_failure(env, 'tls_unreadable')

    def test_invalid_configuration(self):
        invalid = self.root / 'invalid'
        for contents in ('not a PEM file\n', ''):
            invalid.write_text(contents)
            for name in VARIABLES:
                with self.subTest(name=name, contents=contents):
                    env = self.environment()
                    env[name] = str(invalid)
                    self.assert_startup_failure(env, 'tls_invalid')

    def test_key_mismatch(self):
        env = self.environment()
        env['GATEPOST_TLS_KEY'] = str(self.certs / 'gate2/key.pem')
        self.assert_startup_failure(env, 'tls_key_mismatch')

    def test_plaintext_mode(self):
        self.start(tls=False, mac=False)
        with socket.create_connection(('127.0.0.1', self.port), timeout=3) as peer:
            peer.sendall(f'LOOKUP {LEGACY}\n'.encode())
            self.assertEqual(exact(peer, 6), b'FOUND\n')
        with socket.create_connection(('127.0.0.1', self.port), timeout=3) as peer:
            self.assertEqual(self.rpc(peer, 1, LEGACY), (2, b'FOUND'))
        modes = self.diagnostics('gate_listener')
        self.assertEqual([line['state'] for line in modes], ['plaintext'])

    def test_production_requires_credentials(self):
        self.assert_startup_failure(self.environment(tls=False), 'tls_required')

    def test_test_build_starts_plaintext(self):
        self.start(tls=False, mac=False)
        self.assertIsNone(self.hub.poll())
        self.stop()
        self.assertEqual([line['state'] for line in self.diagnostics('gate_listener')],
                         ['plaintext'])

    def test_dc_probe_uses_tls_sync_port(self):
        for tls, listening_port, expected in ((True, 8443, b'connected'),
                                              (True, 8080, b'failed'),
                                              (False, 8080, b'connected')):
            with self.subTest(tls=tls, listening_port=listening_port):
                self.logs = b''
                with socket.socket() as listener:
                    # The sync test's stub can leave this port in TIME_WAIT.
                    listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
                    listener.bind(('127.0.0.1', listening_port))
                    listener.listen(8)
                    env = self.environment(tls=tls)
                    env.update(GATEPOST_DC_PROBE='1', GATEPOST_DC_HOST='127.0.0.1')
                    try:
                        self.launch(env, binary=HUB if tls else HUB_TEST)
                        self.assertTrue(select.select([self.hub.stdout], [], [], 5)[0],
                                        'hub startup timed out')
                        self.assertTrue(self.hub.stdout.readline().startswith(b'listening='))
                        self.wait_for_log(b'event=dc_link state=' + expected, timeout=5)
                    finally:
                        self.stop()

    def test_dc_sync_uses_probe_host(self):
        plain_port = 8443
        while plain_port == 8443:
            with socket.socket() as listener:
                listener.bind(('127.0.0.1', 0))
                plain_port = listener.getsockname()[1]
        data = self.root / 'tickets.gpb'
        data.write_bytes(b'GPST0001' + b'\0' * 64)
        public, secret = self.root / 'season-public.hex', self.root / 'season-secret.hex'
        subprocess.run([str(Path(HUB).with_name('ticket_sign')), 'keygen', str(public),
                        str(secret)], check=True, capture_output=True, timeout=5)
        stub_log = self.root / 'stub.log'
        command = [sys.executable, str(SOURCE / 'lab/stub.py'),
                   '--data', str(data), '--plain-port', str(plain_port),
                   '--tls-port', '8443', '--credentials-dir', str(self.certs / 'dc'),
                   '--season-key', str(secret), '--season-count', '100', '--season-signer',
                   str(Path(HUB).with_name('ticket_sign'))]
        with stub_log.open('wb') as log:
            stub = subprocess.Popen(command, stdout=subprocess.DEVNULL, stderr=log)
            try:
                deadline = time.monotonic() + 5
                while True:
                    self.assertIsNone(stub.poll(), stub_log.read_text())
                    try:
                        with socket.create_connection(('127.0.0.1', 8443), timeout=.2):
                            break
                    except OSError:
                        self.assertLess(time.monotonic(), deadline, 'stub TLS startup timed out')
                        time.sleep(.05)
                env = self.environment()
                env.update(GATEPOST_SYNC='1', GATEPOST_DC_HOST='127.0.0.1')
                self.launch(env, binary=HUB)
                self.assertTrue(select.select([self.hub.stdout], [], [], 5)[0],
                                'hub startup timed out')
                self.assertTrue(self.hub.stdout.readline().startswith(b'listening='))
                self.wait_for_log(b'event=dc_sync state=available', timeout=15)
                self.assertIn('GET /season.txt HTTP/1.1', stub_log.read_text())
            finally:
                self.stop()
                stub.terminate()
                try:
                    stub.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    stub.kill()
                    stub.wait(timeout=3)


if __name__ == '__main__':
    unittest.main()
