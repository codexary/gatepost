#!/usr/bin/env python3
"""An upgraded gate diagnoses a refused pre-MAC journal without skipping it."""
import hashlib
import hmac
import os
from pathlib import Path
import select
import socket
import subprocess
import tempfile
import time
import unittest

from test_offline_offset import GATED, HUB, stop, wait_for


class OfflineRefusal(unittest.TestCase):
    def test_old_journal_refusal(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            tickets = root / 'tickets.txt'
            tickets.write_text('GP-000000000001\nGP-000000000002\n')
            journal = root / 'gate.offline'
            original = 'a' * 32 + ' gate1 GP-000000000001\n'
            journal.write_text(original)
            reports = root / 'hub.reports'
            reports.touch()
            keys = root / 'keys'
            key = os.urandom(32).hex() + '\n'
            for side in ('hub', 'gate'):
                (keys / side).mkdir(parents=True)
                path = keys / side / 'gate1.hex'
                path.write_text(key)
                path.chmod(0o600)
            with socket.socket() as peer:
                peer.bind(('127.0.0.1', 0))
                port = peer.getsockname()[1]
            env = {name: value for name, value in os.environ.items()
                   if not name.startswith('GATEPOST_')}
            env['GATEPOST_MAC_KEY_DIR'] = str(keys)
            env['GATEPOST_TICKETS_URL'] = (root / 'no-ticket-update').as_uri()
            errors = root / 'gate.stderr'
            hub_errors = root / 'hub.stderr'
            marker = ('level=ERROR event=offline_upload state=failed '
                      'reason=hub_refused offset=0')

            def refusal_lines():
                return [line for line in errors.read_text().splitlines()
                        if 'reason=hub_refused' in line]

            processes = []
            with errors.open('wb') as log, hub_errors.open('wb') as hub_log:
                try:
                    gate = subprocess.Popen(
                        [GATED, '--gate-id', 'gate1', '--hub',
                         f'127.0.0.1:{port}', str(tickets)],
                        env={**env, 'GATEPOST_OFFLINE_FILE': str(journal)},
                        stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                        stderr=log, bufsize=0)
                    processes.append(gate)
                    # No listener: connection refusal must not mean hub refusal.
                    time.sleep(3.2)
                    self.assertIsNone(gate.poll(), errors.read_text())
                    with self.subTest(check='unreachable hub stays silent'):
                        self.assertEqual(refusal_lines(), [])
                    # A valid later report would reach the hub if the gate skipped.
                    later_id, later_ticket = 'b' * 32, 'GP-000000000002'
                    mac = hmac.new(bytes.fromhex(key.strip()),
                                   f'GR1|gate1|{later_id}|{later_ticket}'.encode(),
                                   hashlib.sha256).hexdigest()
                    pending = original + f'{later_id} gate1 {later_ticket} {mac}\n'
                    with journal.open('a') as output:
                        output.write(pending[len(original):])
                    hub = subprocess.Popen(
                        [HUB, str(tickets), str(port), 'pool'],
                        env={**env, 'GATEPOST_REPORT_FILE': str(reports)},
                        stdout=subprocess.PIPE, stderr=hub_log)
                    processes.append(hub)
                    ready, _, _ = select.select([hub.stdout], [], [], 3)
                    self.assertTrue(ready, 'hub did not start')
                    self.assertTrue(hub.stdout.readline().startswith(b'listening='))
                    wait_for(lambda: any('event=report ' in line and
                                         'reason=mac_missing' in line
                                         for line in hub_errors.read_text().splitlines()),
                             'hub did not refuse the pre-MAC report')
                    with self.subTest(check='first refusal is logged'):
                        wait_for(lambda: bool(refusal_lines()),
                                 'gate did not log the refused report', timeout=3)
                        self.assertEqual(len(refusal_lines()), 1)
                        self.assertTrue(refusal_lines()[0].endswith(marker))
                    # Keep retrying the same record without repeating its diagnostic.
                    time.sleep(3.2)
                    self.assertIsNone(gate.poll(), errors.read_text())
                    with self.subTest(check='retries keep exactly one diagnostic'):
                        self.assertEqual(len(refusal_lines()), 1, errors.read_text())
                        self.assertTrue(refusal_lines()[0].endswith(marker))
                    with self.subTest(check='refused report remains pending'):
                        self.assertEqual(reports.read_text(), '')
                        self.assertEqual(journal.read_text(), pending)
                finally:
                    for process in reversed(processes):
                        stop(process)


if __name__ == '__main__':
    unittest.main()
