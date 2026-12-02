#!/usr/bin/env python3
"""Gate TLS startup, mutual authentication, deadlines and link transitions."""
import datetime
import hashlib
import hmac
import itertools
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
import threading
import time
import unittest

GATED, GATED_TEST, HUB, HUB_TEST, SIGN = map(os.path.abspath, sys.argv[1:])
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

    def read_available_logs(self):
        fd = self.process.stderr.fileno()
        while select.select([fd], [], [], 0)[0]:
            part = os.read(fd, 65536)
            if not part:
                break
            self.logs += part
        return self.logs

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

    def gate_command(self, port=1, gate_id='gate1', binary=GATED):
        return [binary, '--gate-id', gate_id, '--hold-ms', '1', '--hub',
                f'127.0.0.1:{port}', str(self.tickets)]

    def start_gate(self, port, env=None, gate_id='gate1', binary=None):
        env = env or self.environment()
        if binary is None:
            binary = GATED if 'GATEPOST_TLS_CA' in env else GATED_TEST
        gate = Daemon(self.gate_command(port, gate_id, binary), env)
        self.addCleanup(gate.stop)
        state = b'tls' if 'GATEPOST_TLS_CA' in env else b'plaintext'
        gate.wait_for_log(b'event=hub_transport gate=' + gate_id.encode() + b' state=' + state + b'\n')
        return gate

    def start_hub(self, tls=True, environment=None):
        with socket.socket() as listener:
            listener.bind(('127.0.0.1', 0))
            port = listener.getsockname()[1]
        hub = Daemon([HUB if tls else HUB_TEST, str(self.tickets), str(port), 'pool'],
                     environment or self.environment('hub', tls))
        self.addCleanup(hub.stop)
        self.assertTrue(hub.output_line().startswith(b'listening='))
        hub.wait_for_log(b'event=gate_listener state=' + (b'tls' if tls else b'plaintext') + b'\n')
        return hub, port

    def ticket_hub(self, environment=None):
        env = environment or self.environment('hub')
        env.update(GATEPOST_STATUS='1', GATEPOST_STATUS_HOSTS='nobody.invalid')
        hub, port = self.start_hub(environment=env)
        hub.wait_for_log(b'event=ticket_listener port=8444 state=tls\n')
        return hub, port

    def ticket_gate(self, port, environment=None, previous=None):
        local = self.root / 'downloaded.txt'
        if previous is not None:
            local.write_bytes(previous)
        env = environment or self.environment()
        env.pop('GATEPOST_TICKETS_URL', None)
        result = subprocess.run([GATED, '--gate-id', 'gate1', '--hub', f'127.0.0.1:{port}',
                                 str(local)], env=env, input='', text=True,
                                capture_output=True, timeout=5)
        self.assertEqual(result.returncode, 0, result)
        return local, result

    def ticket_metrics(self):
        context = ssl.create_default_context(cafile=str(self.certs / 'gate1/ca.pem'))
        context.load_cert_chain(str(self.certs / 'gate1/chain.pem'),
                                str(self.certs / 'gate1/key.pem'))
        with socket.create_connection(('127.0.0.1', 8444), timeout=2) as peer:
            with context.wrap_socket(peer, server_hostname='hub.venue.lan') as tls:
                tls.settimeout(2)
                tls.sendall(b'GET /metrics HTTP/1.1\r\nHost: hub.venue.lan:8444\r\n\r\n')
                response = bytearray()
                while True:
                    block = tls.recv(8192)
                    if not block:
                        break
                    response.extend(block)
        self.assertTrue(response.startswith(b'HTTP/1.1 200'), response[:120])
        found = re.search(rb'gatepost_http_requests_total\{route="tickets",status="304"\} (\d+)',
                          response)
        return int(found.group(1)) if found else 0

    def test_ticket_download_and_conditional_get_over_tls(self):
        _, port = self.ticket_hub()
        with socket.create_connection(('127.0.0.1', 8081), timeout=2) as plain:
            plain.settimeout(2)
            plain.sendall(b'GET /tickets HTTP/1.1\r\nHost: 127.0.0.1:8081\r\n\r\n')
            self.assertTrue(plain.recv(128).startswith(b'HTTP/1.1 400'))
        local, first = self.ticket_gate(port)
        self.assertEqual(local.read_bytes(), self.tickets.read_bytes())
        etag = local.with_name(local.name + '.etag')
        self.assertTrue(etag.read_text().startswith('"'))
        self.assertNotIn('event=ticket_fetch state=failed', first.stderr)
        before = self.ticket_metrics()
        timestamp = local.stat().st_mtime_ns
        local, second = self.ticket_gate(port)
        self.assertEqual(self.ticket_metrics(), before + 1)
        self.assertEqual(local.stat().st_mtime_ns, timestamp)
        self.assertEqual(local.read_bytes(), self.tickets.read_bytes())
        self.assertNotIn('event=ticket_fetch state=failed', second.stderr)

    def test_ticket_download_rejects_wrong_hub_name(self):
        env = self.environment('hub')
        # The dc certificate has serverAuth but names api.elsworne.example, not hub.venue.lan.
        env['GATEPOST_TLS_CERT'] = str(self.certs / 'dc/chain.pem')
        env['GATEPOST_TLS_KEY'] = str(self.certs / 'dc/key.pem')
        _, port = self.ticket_hub(env)
        old = b'GP-999999999999\n'
        local, gate = self.ticket_gate(port, previous=old)
        self.assertEqual(local.read_bytes(), old)
        self.assertIn('event=ticket_fetch state=failed http=0 curl=60 '
                      'reason=tls_certificate', gate.stderr)

    def test_ticket_download_uses_configured_hub_name(self):
        env = self.environment('hub')
        env['GATEPOST_TLS_CERT'] = str(self.certs / 'dc/chain.pem')
        env['GATEPOST_TLS_KEY'] = str(self.certs / 'dc/key.pem')
        env['GATEPOST_TLS_SERVER_NAME'] = 'api.elsworne.example'
        _, port = self.ticket_hub(env)
        gate_env = self.environment()
        gate_env['GATEPOST_TLS_SERVER_NAME'] = 'api.elsworne.example'
        local, gate = self.ticket_gate(port, environment=gate_env)
        self.assertEqual(local.read_bytes(), self.tickets.read_bytes())
        self.assertNotIn('event=ticket_fetch state=failed', gate.stderr)

    def test_ticket_download_rejects_other_ca(self):
        _, port = self.ticket_hub()
        env = self.environment()
        env['GATEPOST_TLS_CA'] = str(self.foreign / 'gate1/ca.pem')
        old = b'GP-999999999999\n'
        local, gate = self.ticket_gate(port, environment=env, previous=old)
        self.assertEqual(local.read_bytes(), old)
        self.assertIn('reason=tls_certificate', gate.stderr)
        self.assertNotIn('reason=timeout', gate.stderr)

    def test_ticket_download_reports_connect_failure(self):
        # No status listener exists on 8444 in this test.
        old = b'GP-999999999999\n'
        local, gate = self.ticket_gate(1, previous=old)
        self.assertEqual(local.read_bytes(), old)
        self.assertIn('reason=connect', gate.stderr)

    def test_ticket_fetch_logs_reason_change_without_repeats(self):
        env = self.environment()
        env.pop('GATEPOST_TICKETS_URL')
        gate = self.start_gate(1, env)
        connect = (b'event=ticket_fetch state=failed http=0 curl=7 reason=connect '
                   b'phase=connect received=0 expected=unknown\n')
        certificate = (b'event=ticket_fetch state=failed http=0 curl=60 '
                       b'reason=tls_certificate phase=tls received=0 expected=unknown\n')
        gate.wait_for_log(connect)
        # The next fetch is 20 seconds after startup; leave 8444 closed for that retry.
        time.sleep(22)
        self.assertIsNone(gate.process.poll())
        self.assertEqual(gate.read_available_logs().count(connect), 1)
        self.assertNotIn(certificate, gate.logs)
        env = self.environment('hub')
        env['GATEPOST_TLS_CERT'] = str(self.certs / 'dc/chain.pem')
        env['GATEPOST_TLS_KEY'] = str(self.certs / 'dc/key.pem')
        self.ticket_hub(env)
        gate.wait_for_log(certificate, timeout=25)
        logs = gate.stop()
        failures = [line for line in logs.splitlines() if b'event=ticket_fetch state=failed' in line]
        self.assertEqual(len(failures), 2, failures)
        self.assertEqual(logs.count(connect), 1)
        self.assertEqual(logs.count(certificate), 1)

    def test_ticket_download_hub_rejects_gate_certificate(self):
        env = self.environment('hub')
        # The hub serves its normal certificate but trusts only the foreign CA for clients.
        env['GATEPOST_TLS_CA'] = str(self.foreign / 'hub/ca.pem')
        hub, port = self.ticket_hub(env)
        old = b'GP-999999999999\n'
        local, gate = self.ticket_gate(port, previous=old)
        self.assertEqual(local.read_bytes(), old)
        self.assertIn('event=ticket_fetch state=failed http=0 curl=56 '
                      'reason=connection', gate.stderr)
        self.assertNotIn('reason=timeout', gate.stderr)
        hub.wait_for_log(b'event=status_client state=handshake_failed '
                         b'reason=certificate_untrusted peer=127.0.0.1\n')

    def test_ticket_http_override_warns_with_tls(self):
        env = self.environment()
        env['GATEPOST_TICKETS_URL'] = 'http://127.0.0.1:1/tickets'
        gate = self.start_gate(1, env, binary=GATED_TEST)
        warning = b'event=ticket_source state=plaintext reason=url_override\n'
        gate.wait_for_log(warning)
        self.assertIsNone(gate.process.poll())
        self.assertEqual(gate.stop().count(warning), 1)

    def test_production_ticket_http_override_refuses_startup(self):
        failure = b'level=ERROR event=startup state=failed reason=ticket_url_plaintext\n'
        for scheme in ('http', 'HTTP'):
            with self.subTest(scheme=scheme):
                env = self.environment()
                env['GATEPOST_TICKETS_URL'] = f'{scheme}://127.0.0.1:1/tickets'
                process = subprocess.Popen(self.gate_command(), env=env,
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
                self.assertEqual(errors.count(failure), 1, errors)
                self.assertNotIn(b'event=ticket_fetch', errors)

    def test_production_ticket_file_override_starts(self):
        source = self.root / 'source.txt'
        source.write_bytes(self.tickets.read_bytes())
        env = self.environment()
        env['GATEPOST_TICKETS_URL'] = source.as_uri()
        gate = self.start_gate(1, env)
        self.assertIsNone(gate.process.poll())
        self.scan(gate)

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

    def test_invalid_tls_server_name_refuses_startup(self):
        env = self.environment()
        env['GATEPOST_TLS_SERVER_NAME'] = 'hub..venue.lan'
        self.assert_startup_failure(env, 'invalid_tls_server_name')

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

    def test_no_hub_without_credentials(self):
        env = self.environment(tls=False)
        result = subprocess.run([GATED, '--gate-id', 'gate1', str(self.tickets)], env=env,
                                input=self.barcodes[0] + '\n', text=True,
                                capture_output=True, timeout=5)
        self.assertEqual((result.returncode, result.stdout), (0, 'ACCEPT\n'))

    def test_production_requires_credentials(self):
        self.assert_startup_failure(self.environment(tls=False), 'tls_required')

    def test_test_build_starts_plaintext(self):
        gate = self.start_gate(1, self.environment(tls=False))
        self.assertIsNone(gate.process.poll())
        self.assertIn(b'event=hub_transport gate=gate1 state=plaintext\n', gate.stop())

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
                                match = re.fullmatch(
                                    rb'list=(none|[0-9a-f]{64}( confirmed_age=(0|[1-9][0-9]{0,7}))?)',
                                    payload)
                                self.assertIsNotNone(match)
                                if match.group(3) is not None:
                                    self.assertLessEqual(int(match.group(3)), 31536000)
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
        self.assert_offline(gate, b'certificate_name_mismatch')
        self.assertTrue(server.names)
        self.assertEqual(set(server.names), {'hub.venue.lan'})

    def test_configured_server_name_mismatch(self):
        server = self.rejecting_server(self.certs / 'hub')
        env = self.environment()
        env['GATEPOST_TLS_SERVER_NAME'] = 'other.venue.lan'
        gate = self.start_gate(server.port, env)
        self.scan(gate)
        self.assert_offline(gate, b'certificate_name_mismatch')
        self.assertTrue(server.names)
        self.assertEqual(set(server.names), {'other.venue.lan'})

    def test_configured_server_name_matches(self):
        env = self.environment('hub')
        env['GATEPOST_TLS_CERT'] = str(self.certs / 'dc/chain.pem')
        env['GATEPOST_TLS_KEY'] = str(self.certs / 'dc/key.pem')
        env['GATEPOST_TLS_SERVER_NAME'] = 'api.elsworne.example'
        hub, port = self.start_hub(environment=env)
        gate_env = self.environment()
        gate_env['GATEPOST_TLS_SERVER_NAME'] = 'api.elsworne.example'
        gate = self.start_gate(port, gate_env)
        self.scan(gate)
        hub.wait_for_log(b'event=scan gate=gate1 ticket=' + self.barcodes[0].encode() +
                         b' result=ACCEPT ')
        gate.wait_for_log(b'event=hub_link gate=gate1 state=online\n')

    def test_foreign_server_ca(self):
        server = self.rejecting_server(self.foreign / 'hub')
        gate = self.start_gate(server.port)
        self.scan(gate)
        self.assert_offline(gate, b'certificate_untrusted')

    def test_tls12_refused(self):
        server = self.rejecting_server(self.certs / 'hub', tls12=True)
        gate = self.start_gate(server.port)
        self.scan(gate)
        self.assert_offline(gate, b'rejected_by_peer')

    def test_handshake_deadline(self):
        server = self.rejecting_server(self.certs / 'hub', silent=True)
        gate = self.start_gate(server.port)
        # 300 ms RPC budget + 700 ms for scheduling, scanner IPC and a link check.
        self.assertLess(self.scan(gate, timeout=1), 1.0)
        self.assert_offline(gate, b'timeout')

    def dated_gate_environment(self, name, start_day, end_day):
        role = self.root / name
        role.mkdir()
        for filename in ('ca.pem', 'key.pem'):
            (role / filename).write_bytes((self.certs / 'gate1' / filename).read_bytes())
        request = role / 'leaf.csr'
        leaf = role / 'leaf.crt'
        extensions = role / 'leaf.ext'
        extensions.write_text('basicConstraints=critical,CA:FALSE\n'
                              'keyUsage=critical,digitalSignature\n'
                              'extendedKeyUsage=clientAuth\n'
                              'subjectAltName=URI:urn:elsworne:gatepost:gate:gate1\n')
        subprocess.run(['openssl', 'req', '-new', '-key', str(role / 'key.pem'),
                        '-out', str(request), '-subj', '/CN=gate1'],
                       check=True, capture_output=True)
        (role / 'index.txt').touch()
        (role / 'serial').write_text('1000\n')
        (role / 'newcerts').mkdir()
        config = role / 'ca.cnf'
        config.write_text('[ ca ]\ndefault_ca = venue\n[ venue ]\n'
                          f'database = {role / "index.txt"}\nserial = {role / "serial"}\n'
                          f'new_certs_dir = {role / "newcerts"}\n'
                          f'certificate = {self.certs / "issuer/venue.crt"}\n'
                          f'private_key = {self.certs / "issuer/venue.key"}\n'
                          'default_md = default\npolicy = names\ncopy_extensions = none\n'
                          '[ names ]\ncommonName = supplied\n')
        now = datetime.datetime.now(datetime.timezone.utc)
        date = lambda days: (now + datetime.timedelta(days=days)).strftime('%y%m%d%H%M%SZ')
        subprocess.run(['openssl', 'ca', '-batch', '-config', str(config), '-in', str(request),
                        '-out', str(leaf), '-startdate', date(start_day), '-enddate', date(end_day),
                        '-extfile', str(extensions)], check=True, capture_output=True)
        (role / 'chain.pem').write_bytes(leaf.read_bytes() +
                                       (self.certs / 'issuer/venue.crt').read_bytes())
        env = self.environment()
        env.update(GATEPOST_TLS_CA=str(role / 'ca.pem'),
                   GATEPOST_TLS_CERT=str(role / 'chain.pem'),
                   GATEPOST_TLS_KEY=str(role / 'key.pem'))
        return env

    def test_not_yet_valid_own_certificate_at_startup(self):
        env = self.dated_gate_environment('future-gate', 1, 2)
        gate = self.start_gate(1, env)
        logs = gate.read_available_logs()
        self.assertEqual(logs.count(b'event=tls_certificate state=not_yet_valid\n'), 1)
        self.assertIsNone(gate.process.poll())

    def test_expired_own_certificate_rejected_after_handshake(self):
        hub, port = self.start_hub()
        env = self.dated_gate_environment('expired-gate', -2, -1)
        gate = self.start_gate(port, env)
        self.scan(gate)
        self.assert_offline(gate, b'rejected_by_peer')
        self.scan(gate, self.barcodes[1])
        logs = gate.stop()
        lines = [line for line in logs.splitlines() if b'event=hub_link ' in line]
        self.assertEqual(len(lines), 1, lines)
        self.assertTrue(lines[0].endswith(
            b'event=hub_link gate=gate1 state=offline reason=rejected_by_peer'), lines)
        hub.wait_for_log(b'event=tls_handshake state=failed '
                         b'reason=certificate_expired peer=127.0.0.1\n')

    def test_log_once_and_reason_change(self):
        server = self.rejecting_server(self.certs / 'dc')
        gate = self.start_gate(server.port)
        start = time.monotonic()
        for barcode in self.barcodes[:3]:
            self.scan(gate, barcode)
        self.assert_offline(gate, b'certificate_name_mismatch')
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
        self.assertTrue(lines[0].endswith(b'state=offline reason=certificate_name_mismatch'))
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
