#!/usr/bin/env python3
"""A gate with public keys admits only listed, authentic tickets for its event."""
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

GATED, SIGN = map(os.path.abspath, sys.argv[1:])
sys.argv[1:] = []


class SignedGate(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.directory.cleanup)
        root = Path(cls.directory.name)
        public = {}
        for key_id in ('season1', 'season2'):
            public[key_id] = root / (key_id + '.public')
            subprocess.run([SIGN, 'keygen', str(public[key_id]),
                            str(root / (key_id + '.secret'))], check=True,
                           capture_output=True, timeout=5)

        def sign(key_id, event, secret_id=None):
            csv = root / 'tickets.csv'
            csv.write_text(f'{event},ticket42,A1\n', encoding='ascii')
            return subprocess.check_output(
                [SIGN, 'sign', str(root / ((secret_id or key_id) + '.secret')),
                 key_id, str(csv)], text=True, timeout=5).strip()

        cls.valid = sign('season1', 'event7')
        message, signature = cls.valid.rsplit('|', 1)
        cls.uppercase = message + '|' + signature.upper()
        cls.changed = cls.valid.replace('ticket42', 'ticket43')
        cls.other_event = sign('season1', 'event8')
        cls.second_key = sign('season2', 'event7')
        cls.unknown_key = sign('season3', 'event7', secret_id='season2')
        cls.tickets = root / 'tickets.txt'
        cls.tickets.write_text('\n'.join((cls.valid, cls.uppercase, cls.changed,
                                          cls.other_event, cls.second_key,
                                          cls.unknown_key)) + '\n', encoding='ascii')
        cls.one_key = root / 'one-key.txt'
        cls.both_keys = root / 'both-keys.txt'
        first = 'season1:' + public['season1'].read_text(encoding='ascii')
        cls.one_key.write_text(first, encoding='ascii')
        cls.both_keys.write_text(first + 'season2:' +
                                 public['season2'].read_text(encoding='ascii'), encoding='ascii')
        cls.mapped = root / 'tickets.gpb'
        cls.mapped.write_bytes(b'GPST0001' + struct.pack('<Q', 1) +
                               struct.pack('<I', 128) + bytes(12) +
                               b'GP-000000000000\0'.ljust(128, b'\0'))

    def environment(self, keys):
        env = {name: value for name, value in os.environ.items()
               if not name.startswith('GATEPOST_')}
        env.update(GATEPOST_PUBLIC_KEYS=str(keys), GATEPOST_EVENT_ID='event7')
        return env

    def scan(self, barcode, keys):
        result = subprocess.run([GATED, '--scanner', 'stdin', '--outputs', 'stdout',
                                 str(self.tickets)], env=self.environment(keys),
                                input=barcode + '\n', text=True,
                                capture_output=True, timeout=5)
        return result.returncode, result.stdout

    def test_01_valid_ticket(self):
        self.assertEqual(self.scan(self.valid, self.one_key), (0, 'ACCEPT\n'))

    def test_02_uppercase_signature(self):
        self.assertEqual(self.scan(self.uppercase, self.one_key), (0, 'REJECT\n'))

    def test_03_changed_signed_message(self):
        self.assertEqual(self.scan(self.changed, self.one_key), (0, 'REJECT\n'))

    def test_04_other_event(self):
        self.assertEqual(self.scan(self.other_event, self.one_key), (0, 'REJECT\n'))

    def test_05_key_transition(self):
        for label, barcode, expected in (('second key', self.second_key, 'ACCEPT\n'),
                                         ('unknown key', self.unknown_key, 'REJECT\n')):
            with self.subTest(key=label):
                self.assertEqual(self.scan(barcode, self.both_keys), (0, expected))

    def test_06_mapped_list_fails_before_scanning(self):
        process = subprocess.Popen([GATED, '--scanner', 'stdin', str(self.mapped)],
                                   env=self.environment(self.one_key), stdin=subprocess.PIPE,
                                   stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        exited = False
        try:
            # Keep stdin open and send nothing: startup must fail without a scan or EOF.
            try:
                process.wait(timeout=2)
                exited = True
            except subprocess.TimeoutExpired:
                process.terminate()
            stdout, stderr = process.communicate(timeout=3)
        finally:
            if process.poll() is None:
                process.kill()
                process.communicate(timeout=3)
        diagnostic = 'event=startup state=failed reason=signed_tickets_need_text_list'
        matches = [line for line in stderr.splitlines()
                   if line == diagnostic or line.endswith(' ' + diagnostic)]
        self.assertTrue(exited and process.returncode != 0 and stdout == '' and len(matches) == 1,
                        (exited, process.returncode, stdout, stderr))


if __name__ == '__main__':
    unittest.main(verbosity=2)
