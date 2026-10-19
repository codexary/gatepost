#!/usr/bin/env python3
"""Gate TLS startup, mutual authentication, deadlines and link transitions."""
import hashlib
import hmac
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

GATED, HUB, SIGN = map(os.path.abspath, sys.argv[1:])
sys.argv[1:] = []
SOURCE = Path(__file__).resolve().parents[1]
VARIABLES = ('GATEPOST_TLS_CA', 'GATEPOST_TLS_CERT', 'GATEPOST_TLS_KEY')


class Server:
    """Switch between TLS and silent TCP without a port-rebinding race."""
    def __init__(self, certificate, silent=False, tls12=False):
        self.context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        self.context.load_cert_chain(str(certificate / 'chain.pem'),
                                     str(certificate / 'key.pem'))
        if tls12:
            self.context.maximum_version = ssl.TLSVersion.TLSv1_2
        self.names = []
        self.context.set_servername_callback(lambda peer, name, ctx: self.names.append(name))
        self.listener = socket.socket()
        self.listener.bind(('127.0.0.1', 0))
        self.listener.listen(32)
        self.listener.settimeout(0.1)
        self.port = self.listener.getsockname()[1]
        self.silent = silent
        self.stopped = threading.Event()
        self.condition = threading.Condition()
        self.accepted = []
        self.held = []
        self.errors = []
        self.thread = threading.Thread(target=self.serve)
        self.thread.start()

    def serve(self):
        try:
            while not self.stopped.is_set():
                try:
                    peer, _ = self.listener.accept()
                except socket.timeout:
                    continue
                with self.condition:
                    silent = self.silent
                    self.accepted.append(time.monotonic())
                    self.condition.notify_all()
                if silent:
                    self.held.append(peer)
                    continue
                with peer:
                    peer.settimeout(1)
                    try:
                        # A failed handshake is expected for these rejecting servers.
                        with self.context.wrap_socket(peer, server_side=True) as tls:
                            tls.recv(1)
                    except (ssl.SSLError, ConnectionError, socket.timeout):
                        pass
        except BaseException as error:
            self.errors.append(error)

    def wait_for_attempts(self, after, count, span=0, timeout=6):
        deadline = time.monotonic() + timeout
        with self.condition:
            while True:
                attempts = [when for when in self.accepted if when >= after]
                if len(attempts) >= count and attempts[-1] - after >= span:
                    return
                remaining = deadline - time.monotonic()
                if remaining <= 0:
                    raise AssertionError('gate did not retry the connection')
                self.condition.wait(remaining)

    def become_silent(self):
        with self.condition:
            self.silent = True

    def close(self):
        self.stopped.set()
        self.thread.join(timeout=3)
        self.listener.close()
        for peer in self.held:
            peer.close()
        assert not self.thread.is_alive(), 'server thread did not stop'
        if self.errors:
            raise self.errors[0]


class Daemon:
    def __init__(self, command, environment):
        self.process = subprocess.Popen(command, env=environment, stdin=subprocess.PIPE,
                                        stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                        bufsize=0)
        self.logs = b''
        self.stopped = False

    def wait_for_log(self, needle, timeout=5, count=1):
        deadline = time.monotonic() + timeout
        fd = self.process.stderr.fileno()
        while self.logs.count(needle) < count:
            remaining = deadline - time.monotonic()
            assert remaining > 0, f'missing {needle!r}: {self.logs!r}'
            if select.select([fd], [], [], remaining)[0]:
                part = os.read(fd, 65536)
                assert part, f'closed log before {needle!r}: {self.logs!r}'
                self.logs += part

    def output_line(self, timeout=5):
        deadline = time.monotonic() + timeout
        result = b''
        fd = self.process.stdout.fileno()
        while not result.endswith(b'\n'):
            remaining = deadline - time.monotonic()
            assert remaining > 0 and select.select([fd], [], [], remaining)[0], 'output timeout'
            part = os.read(fd, 1)
            assert part, f'daemon exited: {self.logs!r}'
            result += part
        return result

    def stop(self):
        if not self.stopped:
            self.process.terminate()
            try:
                _, errors = self.process.communicate(timeout=5)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.communicate(timeout=3)
                raise
            self.logs += errors
            self.stopped = True
        return self.logs


class GatedTLS(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        directory = tempfile.TemporaryDirectory()
        cls.addClassCleanup(directory.cleanup)
        cls.certs = Path(directory.name) / 'certs'
        cls.foreign = Path(directory.name) / 'foreign'
        for root in (cls.certs, cls.foreign):
            subprocess.run(['sh', str(SOURCE / 'lab/device-certs.sh'), str(root)],
                           check=True, capture_output=True, timeout=10)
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
            (leaf / 'ca.pem').write_bytes((cls.certs / 'gate1/ca.pem').read_bytes())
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
        self.barcodes = [f'GP-{number:012d}' for number in range(6)]
        self.tickets.write_text('\n'.join(self.barcodes) + '\n')
        self.journal = self.root / 'offline'
        self.reports = self.root / 'reports'
        self.keys = self.root / 'keys'
        self.mac = os.urandom(32)
        for role in ('gate', 'hub'):
            folder = self.keys / role
            folder.mkdir(parents=True)
            key = folder / 'gate1.hex'
            key.write_text(self.mac.hex() + '\n')
            key.chmod(0o600)

    def environment(self, identity='gate1', tls=True):
        env = {name: value for name, value in os.environ.items()
               if not name.startswith('GATEPOST_')}
        env.update(GATEPOST_OFFLINE_FILE=str(self.journal),
                   GATEPOST_REPORT_FILE=str(self.reports),
                   GATEPOST_MAC_KEY_DIR=str(self.keys),
                   GATEPOST_TICKETS_URL='file:///nonexistent-gatepost-ticket-list')
        if tls:
            env.update(zip(VARIABLES, (str(self.certs / identity / name)
                                      for name in ('ca.pem', 'chain.pem', 'key.pem'))))
        return env

    def gate_command(self, port=1, gate_id='gate1'):
        return [GATED, '--gate-id', gate_id, '--hold-ms', '1', '--hub',
                f'127.0.0.1:{port}', str(self.tickets)]

    def start_gate(self, port, env=None, gate_id='gate1'):
        gate = Daemon(self.gate_command(port, gate_id), env or self.environment())
        self.addCleanup(gate.stop)
        state = b'tls' if 'GATEPOST_TLS_CA' in (env or self.environment()) else b'plaintext'
        gate.wait_for_log(b'event=hub_transport gate=' + gate_id.encode() + b' state=' + state + b'\n')
        return gate

    def start_hub(self, tls=True):
        with socket.socket() as listener:
            listener.bind(('127.0.0.1', 0))
            port = listener.getsockname()[1]
        hub = Daemon([HUB, str(self.tickets), str(port), 'pool'],
                     self.environment('hub', tls))
        self.addCleanup(hub.stop)
        self.assertTrue(hub.output_line().startswith(b'listening='))
        hub.wait_for_log(b'event=gate_listener state=' + (b'tls' if tls else b'plaintext') + b'\n')
        return hub, port

    def scan(self, gate, barcode=None, expected=b'ACCEPT\n', timeout=5):
        start = time.monotonic()
        gate.process.stdin.write(((barcode or self.barcodes[0]) + '\n').encode())
        self.assertEqual(gate.output_line(timeout), expected)
        return time.monotonic() - start

    def assert_startup_failure(self, env, reason, gate_id='gate1'):
        # stdin stays open: rejection must happen before the reader or a ticket fetch.
        process = subprocess.Popen(self.gate_command(gate_id=gate_id), env=env,
                                   stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                   stderr=subprocess.PIPE)
        try:
            process.wait(timeout=3)
            output, errors = process.communicate(timeout=3)
        finally:
            if process.poll() is None:
                process.kill()
                process.communicate(timeout=3)
        self.assertEqual(process.returncode, 1)
        self.assertEqual(output, b'')
        self.assertRegex(errors.decode(), r'^time=\d+ level=ERROR event=startup state=failed reason='
                         + reason + r'\n$')

    def test_partial_configuration(self):
        full = self.environment()
        for count in (1, 2):
            for present in itertools.combinations(VARIABLES, count):
                with self.subTest(present=present):
                    self.assert_startup_failure(
                        {name: value for name, value in full.items()
                         if name not in VARIABLES or name in present}, 'tls_incomplete')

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
        invalid.write_bytes((self.certs / 'gate1/chain.pem').read_bytes() +
                            b'-----BEGIN CERTIFICATE-----\ngarbage\n-----END CERTIFICATE-----\n')
        env = self.environment()
        env['GATEPOST_TLS_CERT'] = str(invalid)
        self.assert_startup_failure(env, 'tls_invalid')

    def test_key_mismatch(self):
        env = self.environment()
        env['GATEPOST_TLS_KEY'] = str(self.certs / 'gate2/key.pem')
        self.assert_startup_failure(env, 'tls_key_mismatch')

    def test_gate_mismatch(self):
        env = self.environment()
        # The identity check should run independently of a configured MAC key.
        del env['GATEPOST_MAC_KEY_DIR']
        self.assert_startup_failure(env, 'tls_gate_mismatch', gate_id='gate2')
        for name in ('hub', 'bad-character', 'empty-id', 'long-id', 'no-uri', 'ambiguous'):
            with self.subTest(name=name):
                self.assert_startup_failure(self.environment(name), 'tls_gate_mismatch')

    def test_no_hub_ignores_tls(self):
        env = self.environment(tls=False)
        env['GATEPOST_TLS_CA'] = ''
        result = subprocess.run([GATED, '--gate-id', 'gate1', str(self.tickets)], env=env,
                                input=self.barcodes[0] + '\n', text=True,
                                capture_output=True, timeout=5)
        self.assertEqual((result.returncode, result.stdout), (0, 'ACCEPT\n'))
        self.assertNotIn('hub_transport', result.stderr)

    def signed_tickets(self):
        public, secret = self.root / 'public', self.root / 'secret'
        subprocess.run([SIGN, 'keygen', str(public), str(secret)], check=True,
                       capture_output=True, timeout=5)
        csv = self.root / 'tickets.csv'
        csv.write_text('event7,ticket42,A1\nevent7,ticket43,A2\n')
        self.barcodes = subprocess.check_output(
            [SIGN, 'sign', str(secret), 'season1', str(csv)], text=True, timeout=5).splitlines()
        self.tickets.write_text('\n'.join(self.barcodes) + '\n')
        keyring = self.root / 'keyring'
        keyring.write_text('season1:' + public.read_text())
        return dict(GATEPOST_PUBLIC_KEYS=str(keyring), GATEPOST_EVENT_ID='event7')

    def test_tls_scan_link_and_report(self):
        signing = self.signed_tickets()
        # A valid journal entry exercises a separate TLS report connection and HELLO.
        report_id = 'fedcba98765432100123456789abcdef'
        barcode = self.barcodes[1]
        mac = hmac.new(self.mac, f'GR1|gate1|{report_id}|{barcode}'.encode(),
                       hashlib.sha256).hexdigest()
        self.journal.write_text(f'{report_id} gate1 {barcode} {mac}\n')
        hub, port = self.start_hub()
        gate = self.start_gate(port, dict(self.environment(), **signing))
        self.scan(gate)
        hub.wait_for_log(b'event=scan gate=gate1 ticket=ticket42 result=ACCEPT ')
        gate.wait_for_log(b'event=hub_link gate=gate1 state=online\n')
        # A successful report has no dedicated log; its closed connection follows
        # the scan and link check. Verify the durable record after that close.
        hub.wait_for_log(b'event=connection_close gate=gate1 ', count=3)
        self.assertEqual(self.reports.read_text(), f'{report_id} gate1 {barcode}\n')
        self.scan(gate, expected=b'REJECT\n')
        hub.wait_for_log(b'event=scan gate=gate1 ticket=ticket42 result=REJECT ')
        gate_logs = gate.stop()
        hub_logs = hub.stop()
        self.assertEqual(gate_logs.count(b'event=hub_transport gate=gate1 state=tls\n'), 1)
        self.assertEqual(gate_logs.count(b'event=hub_link gate=gate1 state=online\n'), 1)
        self.assertNotIn(b'event=tls_handshake', hub_logs)
        self.assertNotIn(b'event=tls_identity', hub_logs)
        self.assertNotIn(b'state=offline', gate_logs)
        self.assertTrue(self.reports.exists())
        for secret in (str(self.certs), self.mac.hex(), mac, *self.barcodes):
            self.assertNotIn(secret.encode(), gate_logs)

    def test_tls_close_notify(self):
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.load_cert_chain(str(self.certs / 'hub/chain.pem'),
                                str(self.certs / 'hub/key.pem'))
        context.load_verify_locations(str(self.certs / 'hub/ca.pem'))
        context.verify_mode = ssl.CERT_REQUIRED
        header = struct.Struct('!4sBBHII')
        closed = set()
        deadline = time.monotonic() + 5

        def receive(tls, size):
            data = b''
            while len(data) < size:
                remaining = deadline - time.monotonic()
                self.assertGreater(remaining, 0, 'TLS server receive deadline')
                tls.settimeout(remaining)
                part = tls.recv(size - len(data))
                self.assertTrue(part, 'truncated request')
                data += part
            return data

        with socket.socket() as listener:
            listener.bind(('127.0.0.1', 0))
            listener.listen(8)
            gate = self.start_gate(listener.getsockname()[1])
            gate.process.stdin.write((self.barcodes[0] + '\n').encode())
            while closed != {3, 5}:
                remaining = deadline - time.monotonic()
                self.assertGreater(remaining, 0, 'missing clean scan or link-check close')
                listener.settimeout(remaining)
                peer, _ = listener.accept()
                with peer:
                    peer.settimeout(remaining)
                    with context.wrap_socket(peer, server_side=True,
                                             suppress_ragged_eofs=False) as tls:
                        for expected in ({7}, {3, 5}):
                            magic, version, kind, flags, length, request = header.unpack(
                                receive(tls, header.size))
                            self.assertEqual((magic, version, flags), (b'GTP1', 2, 0))
                            self.assertIn(kind, expected)
                            self.assertLessEqual(length, 4096)
                            payload = receive(tls, length)
                            if kind == 7:
                                self.assertEqual(payload, b'gate1')
                            elif kind == 5:
                                self.assertEqual(payload, b'')
                            reply = {7: b'OK', 3: b'ACCEPT', 5: b'scans=0'}[kind]
                            tls.sendall(header.pack(b'GTP1', 2, kind + 1, 0,
                                                    len(reply), request) + reply)
                        remaining = deadline - time.monotonic()
                        self.assertGreater(remaining, 0, 'TLS close deadline')
                        tls.settimeout(remaining)
                        # Without close_notify this raises SSLEOFError, not b''.
                        self.assertEqual(tls.recv(1), b'')
                        closed.add(kind)
            self.assertEqual(gate.output_line(), b'ACCEPT\n')
            gate.stop()

    def test_plaintext(self):
        hub, port = self.start_hub(tls=False)
        gate = self.start_gate(port, self.environment(tls=False))
        self.scan(gate)
        hub.wait_for_log(b'event=scan gate=gate1 ticket=' + self.barcodes[0].encode() + b' result=ACCEPT ')
        gate.wait_for_log(b'event=hub_link gate=gate1 state=online\n')
        self.assertFalse(self.journal.exists())
        self.assertEqual(gate.stop().count(b'event=hub_transport gate=gate1 state=plaintext\n'), 1)

    def rejecting_server(self, directory, **options):
        server = Server(directory, **options)
        self.addCleanup(server.close)
        return server

    def assert_offline(self, gate, reason):
        gate.wait_for_log(b'event=hub_link gate=gate1 state=offline reason=' + reason + b'\n')
        self.assertTrue(self.journal.exists())
        self.assertIn(self.barcodes[0], self.journal.read_text())

    def test_wrong_server_name(self):
        server = self.rejecting_server(self.certs / 'dc')
        gate = self.start_gate(server.port)
        self.scan(gate)
        self.assert_offline(gate, b'tls_handshake')
        self.assertTrue(server.names)
        self.assertEqual(set(server.names), {'hub.venue.lan'})

    def test_foreign_server_ca(self):
        server = self.rejecting_server(self.foreign / 'hub')
        gate = self.start_gate(server.port)
        self.scan(gate)
        self.assert_offline(gate, b'tls_handshake')

    def test_tls12_refused(self):
        server = self.rejecting_server(self.certs / 'hub', tls12=True)
        gate = self.start_gate(server.port)
        self.scan(gate)
        self.assert_offline(gate, b'tls_handshake')

    def test_handshake_deadline(self):
        server = self.rejecting_server(self.certs / 'hub', silent=True)
        gate = self.start_gate(server.port)
        # 300 ms RPC budget + 700 ms for scheduling, scanner IPC and a link check.
        self.assertLess(self.scan(gate, timeout=1), 1.0)
        self.assert_offline(gate, b'timeout')

    def test_log_once_and_reason_change(self):
        server = self.rejecting_server(self.certs / 'dc')
        gate = self.start_gate(server.port)
        start = time.monotonic()
        for barcode in self.barcodes[:3]:
            self.scan(gate, barcode)
        self.assert_offline(gate, b'tls_handshake')
        # Observe retries across multiple link-check intervals, without sleeping.
        server.wait_for_attempts(start, count=6, span=2)
        server.become_silent()
        start = time.monotonic()
        for barcode in self.barcodes[3:]:
            self.scan(gate, barcode)
        gate.wait_for_log(b'event=hub_link gate=gate1 state=offline reason=timeout\n')
        server.wait_for_attempts(start, count=5, span=2)
        logs = gate.stop()
        lines = [line for line in logs.splitlines() if b'event=hub_link ' in line]
        self.assertEqual(len(lines), 2, lines)
        self.assertTrue(lines[0].endswith(b'state=offline reason=tls_handshake'))
        self.assertTrue(lines[1].endswith(b'state=offline reason=timeout'))

    def test_gate_id_boundary(self):
        env = self.environment('boundary')
        del env['GATEPOST_MAC_KEY_DIR']
        server = self.rejecting_server(self.certs / 'hub', silent=True)
        gate = self.start_gate(server.port, env, gate_id='g' * 63)
        self.scan(gate)
        gate.wait_for_log(b'state=offline reason=timeout\n')


if __name__ == '__main__':
    unittest.main()
