#!/usr/bin/env python3
"""Capture authenticated scans and journal uploads at a small binary-protocol hub."""
import hashlib
import hmac
import os
from pathlib import Path
import queue
import re
import select
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import unittest

GATED, GATED_TEST, SIGN = map(os.path.abspath, sys.argv[1:])
sys.argv[1:] = []
HEADER = struct.Struct('!4sBBHII')
GATE = 'gate-7'


def receive(connection, size):
    data = b''
    while len(data) < size:
        part = connection.recv(size - len(data))
        if not part:
            return None
        data += part
    return data


class FakeHub:
    def __init__(self):
        self.listener = socket.socket()
        self.listener.bind(('127.0.0.1', 0))
        self.listener.listen(8)
        self.listener.settimeout(0.1)
        self.endpoint = f'127.0.0.1:{self.listener.getsockname()[1]}'
        self.online = threading.Event()
        self.online.set()
        self.stopped = threading.Event()
        self.scans = queue.Queue()
        self.reports = queue.Queue()
        self.errors = queue.Queue()
        self.thread = threading.Thread(target=self.serve)
        self.thread.start()

    def serve(self):
        try:
            while not self.stopped.is_set():
                try:
                    connection, _ = self.listener.accept()
                except socket.timeout:
                    continue
                with connection:
                    connection.settimeout(2)
                    if not self.online.is_set():
                        continue
                    while True:
                        header = receive(connection, HEADER.size)
                        if header is None:
                            break
                        magic, version, kind, flags, length, request = HEADER.unpack(header)
                        assert (magic, version, flags) == (b'GTP1', 2, 0)
                        assert length <= 4096
                        payload = receive(connection, length)
                        assert payload is not None
                        if kind == 7:
                            assert payload == GATE.encode()
                            reply = b'OK'
                        elif kind == 5:
                            match = re.fullmatch(
                                rb'list=(none|[0-9a-f]{64}( confirmed_age=(0|[1-9][0-9]{0,7}))?)',
                                payload)
                            assert match is not None
                            if match.group(3) is not None:
                                assert int(match.group(3)) <= 31536000
                            reply = b'scans=0'
                        elif kind == 3:
                            self.scans.put(payload.decode('ascii'))
                            reply = b'ACCEPT'
                        elif kind == 9:
                            self.reports.put(payload.decode('ascii'))
                            reply = b'RECORDED'
                        else:
                            raise AssertionError('unexpected request type')
                        connection.sendall(HEADER.pack(b'GTP1', 2, kind + 1, 0,
                                                       len(reply), request) + reply)
        except BaseException as error:
            self.errors.put(error)

    def close(self):
        self.stopped.set()
        self.thread.join(timeout=3)
        self.listener.close()
        assert not self.thread.is_alive()
        if not self.errors.empty():
            raise self.errors.get()


class GateMac(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.gate_logs = {}
        self.key = os.urandom(32)
        self.key_directory = self.root / 'keys'
        (self.key_directory / 'gate').mkdir(parents=True)
        self.key_file = self.key_directory / 'gate' / (GATE + '.hex')
        with self.key_file.open('x') as file:
            os.chmod(self.key_file, 0o600)
            file.write(self.key.hex() + '\n')
        self.tickets = self.root / 'tickets.txt'
        self.barcodes = [f'GP-{number:012d}' for number in range(3)]
        self.tickets.write_text('\n'.join(self.barcodes) + '\n')
        self.journal = self.root / 'offline.log'
        self.env = {name: value for name, value in os.environ.items()
                    if not name.startswith('GATEPOST_')}
        self.env.update(GATEPOST_OFFLINE_FILE=str(self.journal),
                        GATEPOST_TICKETS_URL='file:///nonexistent-gatepost-ticket-list')

    def signed_tickets(self):
        public, secret = self.root / 'public', self.root / 'secret'
        subprocess.run([SIGN, 'keygen', str(public), str(secret)], check=True,
                       capture_output=True, timeout=5)
        csv = self.root / 'tickets.csv'
        csv.write_text(''.join(f'event7,ticket{number},A1\n' for number in range(3)))
        self.barcodes = subprocess.check_output(
            [SIGN, 'sign', str(secret), 'season1', str(csv)], text=True, timeout=5).splitlines()
        self.tickets.write_text('\n'.join(self.barcodes) + '\n')
        keyring = self.root / 'keyring'
        keyring.write_text('season1:' + public.read_text())
        self.env.update(GATEPOST_PUBLIC_KEYS=str(keyring), GATEPOST_EVENT_ID='event7')

    def start_gate(self, hub):
        path = self.root / f'gate{len(self.gate_logs)}.stderr'
        with path.open('wb') as errors:
            gate = subprocess.Popen([GATED_TEST, '--gate-id', GATE, '--hub', hub.endpoint,
                                     str(self.tickets)], env=self.env, stdin=subprocess.PIPE,
                                    stdout=subprocess.PIPE, stderr=errors, bufsize=0)
        self.gate_logs[gate] = (path, hub)
        return gate

    def stop_gate(self, gate):
        gate.terminate()
        gate.communicate(timeout=5)
        errors = self.gate_logs[gate][0].read_bytes()
        self.assertEqual(gate.returncode, 0, 'gate did not exit cleanly')
        self.assertTrue(self.key.hex().encode() not in errors, 'key must not appear in logs')
        return errors

    def decision_message(self, gate, decision):
        path, hub = self.gate_logs[gate]
        # The in-process fake hub has no stderr; report its recorded errors instead.
        with hub.errors.mutex:
            hub_errors = list(hub.errors.queue)
        received = 'nothing read before timeout' if decision is None else repr(decision)
        return (f'decision={received}; gate stderr={path.read_bytes()!r}; '
                f'fake hub errors={hub_errors!r}')

    def scan(self, gate, barcode, expected=b'ACCEPT\n'):
        gate.stdin.write((barcode + '\n').encode())
        ready, _, _ = select.select([gate.stdout], [], [], 5)
        self.assertTrue(ready, self.decision_message(gate, None) if not ready else None)
        decision = os.read(gate.stdout.fileno(), 7)
        self.assertEqual(decision, expected,
                         self.decision_message(gate, decision) if decision != expected else None)

    def check_mac(self, prefix, identity, barcode, mac):
        self.assertTrue(re.fullmatch('[0-9a-f]{64}', mac) is not None,
                        'MAC must be lowercase hex')
        message = f'{prefix}|{GATE}|{identity}|{barcode}'.encode('ascii')
        expected = hmac.new(self.key, message, hashlib.sha256).hexdigest()
        self.assertTrue(hmac.compare_digest(mac, expected), 'MAC does not verify')

    def flow(self, authenticated, signed):
        if authenticated:
            self.env['GATEPOST_MAC_KEY_DIR'] = str(self.key_directory)
        if signed:
            self.signed_tickets()
        hub = FakeHub()
        self.addCleanup(hub.close)
        gate = self.start_gate(hub)
        macs, sequences = [], []
        try:
            for barcode in self.barcodes[:2]:
                self.scan(gate, barcode)
                payload = hub.scans.get(timeout=3)
                if authenticated:
                    fields = payload.split('|', 3)
                    self.assertEqual(len(fields), 4)
                    gate_id, sequence, mac, ticket = fields
                    self.assertEqual(gate_id, GATE)
                    self.assertTrue(re.fullmatch('[1-9][0-9]*', sequence) is not None)
                    self.assertLessEqual(int(sequence), 2**64 - 1)
                    self.assertEqual(ticket, barcode)
                    self.check_mac('GS1', int(sequence), ticket, mac)
                    sequences.append(sequence)
                    macs.append(mac)
                else:
                    self.assertEqual(payload, barcode)
            if authenticated:
                self.assertNotEqual(*sequences)
            hub.online.clear()
            self.scan(gate, self.barcodes[2])
        finally:
            errors = self.stop_gate(gate)
        line = self.journal.read_text()
        self.assertTrue(line.endswith('\n'))
        fields = line.rstrip('\n').split(' ')
        self.assertEqual(len(fields), 4 if authenticated else 3)
        report_id, gate_id, barcode = fields[:3]
        self.assertTrue(re.fullmatch('[0-9a-f]{32}', report_id) is not None)
        self.assertEqual((gate_id, barcode), (GATE, self.barcodes[2]))
        if authenticated:
            self.check_mac('GR1', report_id, barcode, fields[3])
            macs.append(fields[3])
        hub.online.set()
        gate = self.start_gate(hub)
        try:
            uploaded = hub.reports.get(timeout=5)
            self.assertTrue(uploaded == line[:-1], 'upload must preserve the journal entry')
            hub.online.clear()
            self.scan(gate, barcode, b'REJECT\n')
        finally:
            errors += self.stop_gate(gate)
        for mac in macs:
            self.assertTrue(mac.encode() not in errors, 'MAC must not appear in logs')

    def test_authenticated_legacy(self):
        self.flow(True, False)

    def test_authenticated_signed(self):
        self.flow(True, True)

    def test_unconfigured_legacy(self):
        self.flow(False, False)

    def test_unconfigured_signed(self):
        self.flow(False, True)

    def assert_invalid_key(self):
        self.env['GATEPOST_MAC_KEY_DIR'] = str(self.key_directory)
        result = subprocess.run([GATED, '--gate-id', GATE, str(self.tickets)], env=self.env,
                                input='', text=True, capture_output=True, timeout=5)
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, '')
        lines = result.stderr.splitlines()
        self.assertEqual(len(lines), 1)
        self.assertRegex(lines[0], r'^time=[0-9]+ level=ERROR event=startup state=failed '
                                  r'reason=invalid_mac_key$')

    def test_missing_key(self):
        self.key_file.unlink()
        self.assert_invalid_key()

    def test_invalid_key_files(self):
        for content in ('', '00\n', 'z' * 64 + '\n', self.key.hex(),
                        self.key.hex() + '\r\n', self.key.hex() + '\nextra\n'):
            with self.subTest(length=len(content)):
                self.key_file.write_text(content)
                self.assert_invalid_key()


if __name__ == '__main__':
    unittest.main()
