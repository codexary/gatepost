#!/usr/bin/env python3
"""Gate MAC admission, report persistence, and unconfigured wire compatibility."""
import hashlib
import hmac
import os
import re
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
# Canonical format, deliberately unauthenticated: the hub does not verify signatures.
SIGNATURE = 'a1b2c3d4' * 16
SIGNED = f'GP1|season1|event7|ticket42|A1|{SIGNATURE}'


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
        self.tickets.write_text(BARCODE + '\nGP-000000000001\n' + SIGNED + '\n')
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

    def diagnostics(self, event):
        self.stop()
        logs = b''.join(self.logs)
        for secret in [SIGNED, SIGNATURE, self.key.hex(), self.other_key.hex(), *self.macs]:
            self.assertTrue(secret.encode() not in logs, 'barcode, signature, key or MAC in logs')
        lines = []
        for raw in logs.splitlines():
            if f'event={event} '.encode() not in raw:
                continue
            fields = dict(part.split('=', 1) for part in raw.decode('ascii').split())
            self.assertRegex(fields['time'], r'^[0-9]+$')
            self.assertRegex(fields['gate'], r'^[A-Za-z0-9-]{1,63}$')
            if event == 'scan':
                if 'ticket' in fields:
                    self.assertNotIn('length', fields)
                    self.assertTrue(fields['ticket'] == 'ticket42' or
                                    re.fullmatch(r'GP-[0-9]{12}', fields['ticket']) is not None,
                                    'unchecked ticket field')
                else:
                    self.assertRegex(fields['length'], r'^[0-9]+$')
                self.assertRegex(fields['decision_us'], r'^[0-9]+$')
            if fields.get('result') == 'ERROR':
                self.assertEqual(fields['level'],
                                 'ERROR' if fields.get('reason') == 'storage_failed' else 'WARN')
                self.assertIn(fields.get('reason'), {'mac_missing', 'unknown_gate',
                                                     'mac_invalid', 'invalid_report',
                                                     'mac_required', 'invalid_barcode',
                                                     'report_conflict', 'storage_failed'})
            lines.append(fields)
        return lines

    def assert_refusals(self, event, expected):
        lines = self.diagnostics(event)
        self.assertEqual(len(lines), len(expected), 'one diagnostic per refusal')
        for fields, (reason, gate) in zip(lines, expected):
            with self.subTest(reason=reason, gate=gate):
                self.assertEqual((fields['level'], fields['result'], fields.get('reason'),
                                  fields['gate']),
                                 ('ERROR' if reason == 'storage_failed' else 'WARN',
                                  'ERROR', reason, gate))

    def test_scan_refusal_diagnostics(self):
        self.start()
        bad = '0' * 64
        self.macs.append(bad)
        cases = [
            (BARCODE, 'mac_missing', 'unknown'),
            (SIGNED, 'mac_missing', 'unknown'),
            ('GP-000000000001', 'mac_missing', 'unknown'),
            (f'{GATE}|1|{BARCODE}', 'mac_missing', GATE),
            (self.scan(mac=''), 'mac_missing', GATE),
            (self.scan(gate='missing'), 'unknown_gate', 'missing'),
            (self.scan(mac=bad), 'mac_invalid', GATE),
            (self.scan(gate='gate2'), 'mac_invalid', 'gate2'),
            (self.scan(gate='bad_gate'), 'mac_missing', 'unknown'),
            (self.scan(gate='g' * 64), 'mac_missing', 'unknown'),
            (self.scan(gate='bad\nlevel=INFO'), 'mac_missing', 'unknown'),
            (self.scan(barcode=SIGNED, mac=bad), 'mac_invalid', GATE),
        ]
        for payload, _, _ in cases:
            self.assertEqual(self.rpc(3, payload), (127, b'invalid barcode'))
        self.assert_refusals('scan', [(reason, gate) for _, reason, gate in cases])
        lines = self.diagnostics('scan')
        self.assertEqual(lines[1]['ticket'], 'ticket42')
        self.assertEqual(lines[2]['ticket'], 'GP-000000000001')
        self.assertEqual(lines[-1]['ticket'], 'ticket42')

    def test_report_refusal_diagnostics(self):
        self.start()
        bad = '0' * 64
        self.macs.append(bad)
        cases = [
            (f'{REPORT_ID} {GATE} {BARCODE}', 'mac_missing', GATE),
            (self.report(mac=''), 'mac_missing', GATE),
            (self.report(gate='missing'), 'unknown_gate', 'missing'),
            (self.report(mac=bad), 'mac_invalid', GATE),
            (self.report(gate='gate2'), 'mac_invalid', 'gate2'),
            (self.report(report_id=REPORT_ID.upper()), 'invalid_report', GATE),
            (self.report(gate='bad_gate'), 'invalid_report', 'unknown'),
            (self.report(gate='g' * 64), 'invalid_report', 'unknown'),
            (self.report() + ' extra', 'invalid_report', GATE),
            (self.report() + '\0', 'invalid_report', GATE),
            (self.report(barcode=BARCODE + 'X'), 'invalid_report', GATE),
            ('', 'invalid_report', 'unknown'),
        ]
        for payload, _, _ in cases:
            self.assertEqual(self.rpc(9, payload), (127, b'invalid report'))
        self.assert_refusals('report', [(reason, gate) for _, reason, gate in cases])

    def test_duplicate_reports_have_no_diagnostic(self):
        self.start()
        payload = self.report(barcode=SIGNED)
        for _ in range(3):
            self.assertEqual(self.rpc(9, payload), (10, b'RECORDED'))
        self.stop()
        self.start()
        self.assertEqual(self.rpc(9, payload), (10, b'RECORDED'))
        self.assertEqual(self.diagnostics('report'), [])

    def test_report_collision_diagnostic(self):
        self.start()
        self.assertEqual(self.rpc(9, self.report()), (10, b'RECORDED'))
        self.assertEqual(self.rpc(9, self.report(barcode=SIGNED)), (127, b'report rejected'))
        self.assert_refusals('report', [('report_conflict', GATE)])

    def check_invalid_barcodes(self, configured):
        self.start(configured=configured)
        barcodes = ('', BARCODE + 'X', 'GP-000000\0' + '000001')
        for barcode in barcodes:
            payload = self.scan(barcode=barcode) if configured else barcode
            self.assertEqual(self.rpc(3, payload), (127, b'invalid barcode'))
        gate = GATE if configured else 'unknown'
        self.assert_refusals('scan', [('invalid_barcode', gate)] * len(barcodes))
        self.assertEqual([line['length'] for line in self.diagnostics('scan')],
                         [str(len(barcode)) for barcode in barcodes])

    def test_invalid_barcodes_with_keys(self):
        self.check_invalid_barcodes(configured=True)

    def test_invalid_barcodes_without_keys(self):
        self.check_invalid_barcodes(configured=False)

    def test_report_storage_failure_diagnostic(self):
        self.start()
        self.assertEqual(self.rpc(9, self.report()), (10, b'RECORDED'))
        # A directory at the file path fails even when the test runs as root.
        self.reports.unlink()
        self.reports.mkdir()
        payload = self.report(report_id='0123456789abcdef' * 2, barcode=SIGNED)
        self.assertEqual(self.rpc(9, payload), (127, b'report rejected'))
        self.reports.rmdir()
        self.assertEqual(self.rpc(9, payload), (10, b'RECORDED'))
        self.assert_refusals('report', [('storage_failed', GATE)])

    def test_scan_ticket_fields(self):
        for configured in (False, True):
            with self.subTest(configured=configured):
                self.logs.clear()
                self.start(configured=configured)
                samples = [(SIGNED, 'ticket', 'ticket42'),
                           ('GP-000000000001', 'ticket', 'GP-000000000001'),
                           (BARCODE, 'length', str(len(BARCODE))),
                           ('GP1|truncated', 'length', '13'),
                           ('GP-00000000000x', 'length', '15'),
                           (SIGNED[:-1] + 'A', 'length', str(len(SIGNED)))]
                expected = []
                for barcode, field, value in samples:
                    for attempt in range(2):
                        payload = self.scan(barcode=barcode) if configured else barcode
                        result = 'ACCEPT' if attempt == 0 and barcode in (SIGNED, BARCODE,
                                                     'GP-000000000001') else 'REJECT'
                        self.assertEqual(self.rpc(3, payload), (4, result.encode()))
                        expected.append((field, value, result))
                lines = self.diagnostics('scan')
                self.assertEqual(len(lines), len(expected))
                for fields, (field, value, result) in zip(lines, expected):
                    self.assertEqual(fields[field], value)
                    self.assertEqual(fields['level'], 'INFO')
                    self.assertEqual(fields['result'], result)
                    self.assertNotIn('reason', fields)
                    self.assertEqual(set(fields), {'time', 'level', 'event', 'gate', field,
                                                   'result', 'decision_us'})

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
        self.assertEqual(len(self.diagnostics('scan')), len(payloads) + 1)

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
        self.assertEqual(len(self.diagnostics('report')), len(payloads))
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
                for line in (f'SCAN {barcode}\n', f'SCAN gate2 {barcode}\n',
                             f'SCAN bad_gate {SIGNED}\n'):
                    peer.sendall(line.encode('ascii'))
                    with self.subTest(line=line):
                        self.assertEqual(replies.readline(), b'ERROR\n')
                peer.sendall(f'LOOKUP {barcode}\n'.encode('ascii'))
                self.assertEqual(replies.readline(), b'FOUND\n')
        mac = self.scan_mac('gate2', 1, barcode, self.other_key)
        self.assertEqual(self.rpc(3, self.scan('gate2', 1, barcode, mac)), (4, b'ACCEPT'))
        lines = self.diagnostics('scan')
        self.assertEqual(len(lines), 4)
        for fields, gate in zip(lines[:3], ('unknown', 'gate2', 'unknown')):
            self.assertEqual((fields['level'], fields['gate'], fields['result'],
                              fields.get('reason')), ('WARN', gate, 'ERROR', 'mac_required'))
        self.assertEqual(lines[2]['ticket'], 'ticket42')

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

        lines = self.diagnostics('scan')
        self.assertEqual([line['result'] for line in lines], ['ACCEPT', 'REJECT', 'REJECT'])
        for fields in lines:
            self.assertEqual(fields['level'], 'INFO')
            self.assertEqual(fields['ticket'], barcode)
            self.assertNotIn('reason', fields)

    def test_unconfigured_line_ticket_fields(self):
        self.start(configured=False)
        with socket.create_connection(('127.0.0.1', self.port), timeout=3) as peer:
            with peer.makefile('rb') as replies:
                for barcode, result in ((SIGNED, b'ACCEPT'), (SIGNED, b'REJECT'),
                                        ('GP1|truncated', b'REJECT')):
                    peer.sendall(f'SCAN gate2 {barcode}\n'.encode('ascii'))
                    self.assertEqual(replies.readline(), result + b'\n')
        lines = self.diagnostics('scan')
        self.assertEqual(len(lines), 3)
        self.assertEqual([line['result'] for line in lines], ['ACCEPT', 'REJECT', 'REJECT'])
        self.assertEqual([line['ticket'] for line in lines[:2]], ['ticket42', 'ticket42'])
        self.assertEqual(lines[2]['length'], '13')
        for fields in lines:
            self.assertEqual(fields['level'], 'INFO')
            self.assertNotIn('reason', fields)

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
