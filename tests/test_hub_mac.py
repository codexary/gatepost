#!/usr/bin/env python3
"""Gate MAC admission, report persistence, and unconfigured wire compatibility."""
import hashlib
import hmac
import os
from pathlib import Path
import select
import socket
import struct
import subprocess
import sys
import tempfile
import unittest

HUB = os.path.abspath(sys.argv[1])
sys.argv[1:] = []
HEADER = struct.Struct('!4sBBHII')
GATE = 'g' * 63
BARCODE = 'GP1|' + 'b' * 507
REPORT_ID = 'fedcba98765432100123456789abcdef'


def exact(peer, count):
    result = b''
    while len(result) < count:
        part = peer.recv(count - len(result))
        if not part:
            raise AssertionError('truncated reply')
        result += part
    return result


class HubMac(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.keys = self.root / 'keys'
        (self.keys / 'hub').mkdir(parents=True)
        self.key = os.urandom(32)
        self.other_key = os.urandom(32)
        self.key_file = self.keys / 'hub' / (GATE + '.hex')
        for gate, key in ((GATE, self.key), ('gate2', self.other_key)):
            path = self.keys / 'hub' / (gate + '.hex')
            with path.open('x') as file:
                os.chmod(path, 0o600)
                file.write(key.hex() + '\n')
        self.tickets = self.root / 'tickets.txt'
        self.tickets.write_text(BARCODE + '\nGP-000000000001\n')
        self.reports = self.root / 'reports.log'
        self.logs = []
        self.macs = []
        self.hub = None
        self.addCleanup(self.stop)

    def start(self, configured=True, mode='pool'):
        env = {name: value for name, value in os.environ.items()
               if not name.startswith('GATEPOST_')}
        env['GATEPOST_REPORT_FILE'] = str(self.reports)
        if configured:
            env['GATEPOST_MAC_KEY_DIR'] = str(self.keys)
        with socket.socket() as listener:
            listener.bind(('127.0.0.1', 0))
            self.port = listener.getsockname()[1]
        self.hub = subprocess.Popen([HUB, str(self.tickets), str(self.port), mode],
                                    env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        self.assertTrue(select.select([self.hub.stdout], [], [], 5)[0], 'hub startup timed out')
        self.assertTrue(self.hub.stdout.readline().startswith(b'listening='))

    def stop(self):
        if self.hub is not None:
            self.hub.terminate()
            _, errors = self.hub.communicate(timeout=5)
            self.logs.append(errors)
            self.hub = None

    def rpc(self, kind, payload):
        with socket.create_connection(('127.0.0.1', self.port), timeout=3) as peer:
            if isinstance(payload, str):
                payload = payload.encode('ascii')
            peer.sendall(HEADER.pack(b'GTP1', 2, kind, 0, len(payload), 1) + payload)
            magic, version, reply_kind, flags, length, number = HEADER.unpack(exact(peer, 16))
            self.assertEqual((magic, version, flags, number), (b'GTP1', 2, 0, 1))
            return reply_kind, exact(peer, length)

    def scan_mac(self, gate=GATE, sequence=2**64-1, barcode=BARCODE, key=None):
        value = hmac.new(self.key if key is None else key,
                         f'GS1|{gate}|{sequence}|{barcode}'.encode('ascii'),
                         hashlib.sha256).hexdigest()
        self.macs.append(value)
        return value

    def report_mac(self, gate=GATE, report_id=REPORT_ID, barcode=BARCODE):
        value = hmac.new(self.key, f'GR1|{gate}|{report_id}|{barcode}'.encode('ascii'),
                         hashlib.sha256).hexdigest()
        self.macs.append(value)
        return value

    def scan(self, gate=GATE, sequence=2**64-1, barcode=BARCODE, mac=None):
        if mac is None:
            mac = self.scan_mac(gate, sequence, barcode)
        return f'{gate}|{sequence}|{mac}|{barcode}'

    def report(self, gate=GATE, barcode=BARCODE, report_id=REPORT_ID, mac=None):
        if mac is None:
            mac = self.report_mac(gate, report_id, barcode)
        return f'{report_id} {gate} {barcode} {mac}'

    def refused(self, kind, payload):
        self.assertEqual(self.rpc(kind, payload)[0], 127)

    def test_valid_scan(self):
        self.start()
        self.assertEqual(self.rpc(3, self.scan()), (4, b'ACCEPT'))
        self.assertEqual(self.rpc(3, self.scan()), (4, b'REJECT'))
        barcode = 'GP-000000000001'
        mac = self.scan_mac('gate2', 1, barcode, self.other_key)
        self.assertEqual(self.rpc(3, self.scan('gate2', 1, barcode, mac)), (4, b'ACCEPT'))
        self.stop()
        logs = b''.join(self.logs)
        for secret in [self.key.hex(), self.other_key.hex(), *self.macs]:
            self.assertTrue(secret.encode() not in logs, 'key or MAC appeared in logs')

    def test_invalid_scans_do_not_consume_ticket(self):
        self.start(mode='per-connection')
        correct = self.scan_mac()
        bad = ('0' if correct[0] != '0' else '1') + correct[1:]
        payloads = [BARCODE, f'{GATE}|1|{BARCODE}', self.scan(mac=''),
                    self.scan(mac=bad), self.scan(mac=correct.upper()),
                    self.scan(mac=correct[:-1]), self.scan(mac=correct + '0'),
                    self.scan(mac='z' * 64), self.scan(gate='missing'),
                    self.scan(gate='gate2'), self.scan(gate='../gate'),
                    self.scan(gate='bad_gate'), self.scan(gate='g' * 64),
                    self.scan(barcode=''), self.scan(barcode=BARCODE + 'X'),
                    self.scan(barcode='a b'), self.scan() + '\0']
        for sequence in ('', '0', '-1', '+1', '01', '1x', ' 1', str(2**64)):
            payloads.append(f'{GATE}|{sequence}|{correct}|{BARCODE}')
        for index, payload in enumerate(payloads):
            with self.subTest(case=index):
                self.refused(3, payload)
        self.assertEqual(self.rpc(3, self.scan()), (4, b'ACCEPT'))
        self.stop()
        self.assertEqual(b''.join(self.logs).count(b'event=scan '), 1)

    def test_report_boundary_and_reload(self):
        self.start()
        payload = self.report()
        self.assertEqual(len(payload), 673)
        self.assertEqual(self.rpc(9, payload), (10, b'RECORDED'))
        stored = f'{REPORT_ID} {GATE} {BARCODE}\n'
        self.assertEqual(self.reports.read_text(), stored)
        self.stop()
        self.start()
        self.assertEqual(self.rpc(9, payload), (10, b'RECORDED'))
        self.assertEqual(self.reports.read_text(), stored)
        self.assertEqual(self.rpc(3, self.scan()), (4, b'REJECT'))

    def test_scan_mac_cannot_authenticate_report(self):
        self.start()
        sequence = 0x123456789abcdef0
        mac = self.scan_mac(sequence=sequence)
        self.assertEqual(self.rpc(3, self.scan(sequence=sequence, mac=mac)), (4, b'ACCEPT'))
        report_id = f'{sequence:016x}0123456789abcdef'
        self.refused(9, self.report(report_id=report_id, mac=mac))
        self.assertFalse(self.reports.exists())

    def test_report_mac_covers_id_suffix(self):
        self.start()
        payload = self.report()
        self.assertEqual(self.rpc(9, payload), (10, b'RECORDED'))
        stored = self.reports.read_text()
        changed_id = REPORT_ID[:16] + '0000000000000000'
        changed = changed_id + payload[32:]
        self.refused(9, changed)
        self.assertEqual(self.reports.read_text(), stored)

    def test_invalid_reports_do_not_persist(self):
        self.start()
        correct = self.report_mac()
        bad = ('0' if correct[0] != '0' else '1') + correct[1:]
        payloads = [f'{REPORT_ID} {GATE} {BARCODE}', self.report(mac=''),
                    self.report(mac=bad), self.report(mac=correct.upper()),
                    self.report(mac=correct[:-1]), self.report(mac=correct + '0'),
                    self.report(gate='missing'), self.report(gate='gate2'),
                    self.report(gate='bad_gate'), self.report(gate='g' * 64),
                    self.report(barcode=BARCODE + 'X'), self.report() + ' extra',
                    self.report() + '\0', self.report() + ' ',
                    self.report(report_id=REPORT_ID.upper()),
                    self.report().replace(' ', '', 1),
                    f'{REPORT_ID} {GATE} {BARCODE}{correct}']
        for index, payload in enumerate(payloads):
            with self.subTest(case=index):
                self.refused(9, payload)
        self.assertFalse(self.reports.exists())
        self.assertEqual(self.rpc(9, self.report()), (10, b'RECORDED'))
        self.stop()
        self.assertNotIn(b'event=scan ', b''.join(self.logs))
        for secret in [self.key.hex(), *self.macs]:
            self.assertTrue(secret.encode() not in b''.join(self.logs), 'key or MAC appeared in logs')

    def test_key_file_validation(self):
        self.start()
        for contents in ('', '00\n', self.key.hex(), self.key.hex() + '\r\n',
                         'z' * 64 + '\n', self.key.hex() + '\nextra\n'):
            self.key_file.write_text(contents)
            self.refused(3, self.scan())
            self.refused(9, self.report())
        self.key_file.unlink()
        self.refused(3, self.scan())
        self.refused(9, self.report())
        self.key_file.write_text(self.key.hex() + '\n')
        self.assertEqual(self.rpc(3, self.scan()), (4, b'ACCEPT'))

    def test_configured_line_scans_do_not_consume_ticket(self):
        self.start()
        barcode = 'GP-000000000001'
        with socket.create_connection(('127.0.0.1', self.port), timeout=3) as peer:
            with peer.makefile('rb') as replies:
                for line in (f'SCAN {barcode}\n', f'SCAN gate2 {barcode}\n'):
                    peer.sendall(line.encode('ascii'))
                    with self.subTest(line=line):
                        self.assertEqual(replies.readline(), b'ERROR\n')
                peer.sendall(f'LOOKUP {barcode}\n'.encode('ascii'))
                self.assertEqual(replies.readline(), b'FOUND\n')
        mac = self.scan_mac('gate2', 1, barcode, self.other_key)
        self.assertEqual(self.rpc(3, self.scan('gate2', 1, barcode, mac)), (4, b'ACCEPT'))

    def test_unconfigured_line_scans(self):
        self.start(configured=False)
        barcode = 'GP-000000000001'
        with socket.create_connection(('127.0.0.1', self.port), timeout=3) as peer:
            with peer.makefile('rb') as replies:
                for line, expected in ((f'SCAN {barcode}\n', b'ACCEPT\n'),
                                       (f'SCAN {barcode}\n', b'REJECT\n'),
                                       (f'SCAN gate2 {barcode}\n', b'REJECT\n')):
                    peer.sendall(line.encode('ascii'))
                    self.assertEqual(replies.readline(), expected)

    def test_unconfigured_formats(self):
        self.start(configured=False)
        self.assertEqual(self.rpc(3, BARCODE), (4, b'ACCEPT'))
        report = f'{REPORT_ID} {GATE} GP-000000000001'
        self.assertEqual(self.rpc(9, report), (10, b'RECORDED'))
        self.assertEqual(self.reports.read_text(), report + '\n')
        self.refused(9, self.report())
        self.assertEqual(self.rpc(3, 'GP-000000000001'), (4, b'REJECT'))


if __name__ == '__main__':
    unittest.main()
