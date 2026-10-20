#!/usr/bin/env python3
"""Rejection reasons identify tickets without copying usable signed barcodes."""
import os
from pathlib import Path
import re
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import unittest

GATED, GATED_TEST, SIGN = map(os.path.abspath, sys.argv[1:])
sys.argv[1:] = []
GATE = 'gate-logs'
HEADER = struct.Struct('!4sBBHII')


class RejectingHub:
    """Answer real framed requests; reserve a free port for this test only."""
    def __init__(self, responding=True):
        self.responding = responding
        self.listener = socket.socket()
        self.listener.bind(('127.0.0.1', 0))
        self.endpoint = f'127.0.0.1:{self.listener.getsockname()[1]}'
        self.listener.listen(8)
        self.listener.settimeout(0.1)
        self.stopped = threading.Event()
        self.errors = []
        self.scans = 0
        self.thread = threading.Thread(target=self.serve)
        self.thread.start()

    @staticmethod
    def receive(connection, size):
        data = b''
        while len(data) < size:
            part = connection.recv(size - len(data))
            if not part:
                return None
            data += part
        return data

    def serve(self):
        try:
            while not self.stopped.is_set():
                try:
                    connection, _ = self.listener.accept()
                except socket.timeout:
                    continue
                with connection:
                    if not self.responding:
                        continue
                    connection.settimeout(2)
                    while True:
                        header = self.receive(connection, HEADER.size)
                        if header is None:
                            break
                        magic, version, kind, flags, length, request = HEADER.unpack(header)
                        assert (magic, version, flags) == (b'GTP1', 2, 0)
                        assert length <= 4096
                        assert self.receive(connection, length) is not None
                        if kind == 3:
                            self.scans += 1
                            reply = b'REJECT'
                        else:
                            assert kind in (5, 7)
                            reply = b'scans=0' if kind == 5 else b'OK'
                        connection.sendall(HEADER.pack(b'GTP1', 2, kind + 1, 0,
                                                       len(reply), request) + reply)
        except BaseException as error:
            self.errors.append(error)

    def close(self):
        self.stopped.set()
        self.thread.join(timeout=3)
        self.listener.close()
        assert not self.thread.is_alive()
        if self.errors:
            raise self.errors[0]


class RejectionLogs(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        directory = tempfile.TemporaryDirectory()
        cls.addClassCleanup(directory.cleanup)
        cls.root = Path(directory.name)
        public, secret = cls.root / 'public', cls.root / 'secret'
        subprocess.run([SIGN, 'keygen', str(public), str(secret)], check=True,
                       capture_output=True, timeout=5)
        csv = cls.root / 'tickets.csv'
        csv.write_text('event7,ticket42,A1\nevent8,ticket42,A1\n'
                       'event7,unlisted,A1\nevent7,' + 'Z' * 63 + ',A1\n')
        cls.valid, cls.other_event, cls.unlisted, cls.maximum = subprocess.check_output(
            [SIGN, 'sign', str(secret), 'season1', str(csv)], text=True, timeout=5).splitlines()
        cls.changed = cls.valid.replace('ticket42', 'ticket43')
        cls.bad_signature = cls.valid[:-1] + ('1' if cls.valid[-1] == '0' else '0')
        cls.keyring = cls.root / 'keyring'
        cls.keyring.write_text('season1:' + public.read_text())
        cls.mac = os.urandom(32).hex()
        (cls.root / 'keys' / 'gate').mkdir(parents=True)
        (cls.root / 'keys' / 'gate' / (GATE + '.hex')).write_text(cls.mac + '\n')
        cls.sensitive = [public.read_text().strip(), secret.read_text().strip(), cls.mac]
        for barcode in (cls.valid, cls.other_event, cls.unlisted, cls.maximum,
                        cls.changed, cls.bad_signature):
            cls.sensitive.extend((barcode, barcode.rsplit('|', 1)[1]))

    def run_scans(self, barcodes, signed=True, endpoint=None, merged=False):
        directory = tempfile.TemporaryDirectory(dir=self.root)
        self.addCleanup(directory.cleanup)
        root = Path(directory.name)
        tickets, log = root / 'tickets', root / 'decisions'
        tickets.write_text('\n'.join((self.valid, self.other_event, self.changed,
                                      self.bad_signature, self.maximum,
                                      'GP-000000000000')) + '\n')
        env = {name: value for name, value in os.environ.items()
               if not name.startswith('GATEPOST_')}
        env.update(GATEPOST_OFFLINE_FILE=str(root / 'offline'),
                   GATEPOST_TICKETS_URL='file:///nonexistent-gatepost-ticket-list',
                   GATEPOST_MAC_KEY_DIR=str(self.root / 'keys'))
        if signed:
            env.update(GATEPOST_PUBLIC_KEYS=str(self.keyring), GATEPOST_EVENT_ID='event7')
        # A plaintext --hub needs the test build; stand-alone runs use the production binary.
        args = [GATED_TEST if endpoint else GATED, '--gate-id', GATE]
        if endpoint:
            args += ['--hub', endpoint]
        result = subprocess.run(args + [str(tickets), str(log)], env=env,
                                input='\n'.join(barcodes) + '\n', text=True,
                                stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT if merged else subprocess.PIPE,
                                timeout=5)
        self.assertEqual(result.returncode, 0, 'gate must exit cleanly')
        return result, log.read_text()

    def check(self, barcodes, reasons, fields, signed=True, endpoint=None):
        result, decision_log = self.run_scans(barcodes, signed, endpoint)
        expected = ['REJECT' if reason else 'ACCEPT' for reason in reasons]
        self.assertEqual(result.stdout.splitlines(), expected)
        with self.subTest(assertion='one exact scan line per rejection; none for ACCEPT'):
            lines = [re.sub(r'^time=[0-9]+ ', '', line)
                     for line in result.stderr.splitlines() if 'event=scan' in line]
            self.assertEqual(lines, [f'level=INFO event=scan gate={GATE} {field} '
                                     f'result=REJECT reason={reason}'
                                     for field, reason in zip(fields, reasons) if reason])
        with self.subTest(assertion='decision LOG fields'):
            log_fields = fields if signed else ['barcode=' + code for code in barcodes]
            self.assertTrue(decision_log.splitlines() == [f'{field} result={decision}'
                            for field, decision in zip(log_fields, expected)],
                            'signed decision LOG must use ticket ids, legacy codes or byte lengths')
        sensitive = self.sensitive + [code for code in barcodes if code.startswith('GP1|')]
        sensitive += [code.rsplit('|', 1)[1] for code in barcodes
                      if re.search(r'\|[0-9a-fA-F]{128}$', code)]
        for channel, contents in (('stderr', result.stderr), ('decision LOG', decision_log)):
            with self.subTest(assertion='no signatures, keys or signed barcodes', channel=channel):
                self.assertTrue(all(value not in contents for value in sensitive),
                                'logs must not contain key material or usable signed tickets')
        if all(reason is None for reason in reasons) and endpoint is None:
            self.assertEqual(result.stderr, '', 'ACCEPT adds no stderr diagnostic')

    def test_malformed(self):
        self.check(['GP-000000000000'], ['malformed'], ['ticket=GP-000000000000'])
        for barcode in ('GP1|season1|event7',
                        self.valid.replace('ticket42', 'ticket_42'),
                        self.valid.replace('ticket42', 'Z' * 64),
                        self.valid[:-128] + self.valid[-128:].upper()):
            with self.subTest(case=barcode[:25]):
                self.check([barcode], ['malformed'], [f'length={len(barcode.encode())}'])

    def test_signature_invalid(self):
        for barcode, ticket in ((self.bad_signature, 'ticket42'), (self.changed, 'ticket43'),
                                (self.valid.replace('season1', 'season2'), 'ticket42')):
            with self.subTest(ticket=ticket):
                self.check([barcode], ['signature_invalid'], ['ticket=' + ticket])

    def test_event_mismatch(self):
        self.check([self.other_event], ['event_mismatch'], ['ticket=ticket42'])

    def test_not_in_list(self):
        self.check([self.unlisted], ['not_in_list'], ['ticket=unlisted'])

    def test_already_used_without_hub(self):
        self.check([self.valid] * 2, [None, 'already_used'], ['ticket=ticket42'] * 2)

    def test_already_used_unreachable_hub(self):
        # A broken hub link closes connections without answering requests.
        hub = RejectingHub(responding=False)
        self.addCleanup(hub.close)
        self.check([self.valid] * 2, [None, 'already_used'], ['ticket=ticket42'] * 2,
                   endpoint=hub.endpoint)

    def test_hub_rejected(self):
        hub = RejectingHub()
        self.addCleanup(hub.close)
        # Repeat after it is locally marked used: the hub's decision stays authoritative.
        self.check([self.valid] * 2, ['hub_rejected'] * 2, ['ticket=ticket42'] * 2,
                   endpoint=hub.endpoint)
        self.assertEqual(hub.scans, 2)

    def test_accept_and_maximum_ticket_id(self):
        self.check([self.valid, self.maximum], [None, None],
                   ['ticket=ticket42', 'ticket=' + 'Z' * 63])

    def test_unsigned_reasons_and_unchanged_log(self):
        codes = ['GP-000000000000', 'GP-000000000000', 'GP-000000000001', 'GP-bad']
        self.check(codes, [None, 'already_used', 'not_in_list', 'malformed'],
                   ['ticket=' + code for code in codes[:3]] + ['length=6'], signed=False)
        hub = RejectingHub()
        self.addCleanup(hub.close)
        self.check(codes[:1], ['hub_rejected'], ['ticket=' + codes[0]],
                   signed=False, endpoint=hub.endpoint)

    def test_unsigned_signed_format_diagnostic(self):
        # Formatting is independent of admission mode; the unsigned LOG stays raw.
        result, decision_log = self.run_scans([self.changed], signed=False)
        self.assertEqual(result.stdout, 'REJECT\n')
        lines = [re.sub(r'^time=[0-9]+ ', '', line)
                 for line in result.stderr.splitlines() if 'event=scan' in line]
        self.assertEqual(lines, [f'level=INFO event=scan gate={GATE} '
                                 'ticket=ticket43 result=REJECT reason=malformed'])
        self.assertEqual(decision_log, f'barcode={self.changed} result=REJECT\n')

    def test_rejection_diagnostic_follows_output(self):
        result, _ = self.run_scans([self.other_event], merged=True)
        lines = result.stdout.splitlines()
        self.assertEqual(len(lines), 2)
        self.assertEqual(lines[0], 'REJECT')
        self.assertRegex(lines[1], r'^time=[0-9]+ level=INFO event=scan .*reason=event_mismatch$')


if __name__ == '__main__':
    unittest.main(verbosity=2)
