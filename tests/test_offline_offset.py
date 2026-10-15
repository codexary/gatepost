#!/usr/bin/env python3
"""A running gate resumes uploads after its journal shrinks or is replaced."""
import os
from pathlib import Path
import select
import socket
import subprocess
import sys
import tempfile
import time
import unittest

GATED, HUB = map(os.path.abspath, sys.argv[1:3])
del sys.argv[1:3]


def wait_for(predicate, message, timeout=5):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if predicate():
            return
        time.sleep(.05)
    raise AssertionError(message)


def stop(process):
    if process.poll() is None:
        process.terminate()
        try:
            process.wait(timeout=3)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait(timeout=3)
    for stream in (process.stdin, process.stdout, process.stderr):
        if stream:
            stream.close()


def decision_message(root, decision):
    received = 'nothing read before timeout' if decision is None else repr(decision)
    message = f'decision={received}; gate stderr={(root / "gate.stderr").read_bytes()!r}'
    hub_errors = root / 'hub.stderr'
    if hub_errors.exists():
        message += f'; hub stderr={hub_errors.read_bytes()!r}'
    return message


class OfflineOffset(unittest.TestCase):
    def exercise(self, replaced):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            tickets = [f'GP-{index:012d}' for index in (1, 2, 3)]
            ticket_file = root / 'tickets.txt'
            ticket_file.write_text('\n'.join(tickets) + '\n')
            journal = root / 'gate.offline'
            reports = root / 'hub.reports'
            with socket.socket() as peer:
                peer.bind(('127.0.0.1', 0))
                port = peer.getsockname()[1]
            env = {key: value for key, value in os.environ.items()
                   if not key.startswith('GATEPOST_')}
            processes = []
            with (root / 'gate.stderr').open('w+b') as errors:
                def start_hub():
                    with (root / 'hub.stderr').open('ab') as hub_errors:
                        hub = subprocess.Popen(
                            [HUB, str(ticket_file), str(port), 'pool'],
                            env={**env, 'GATEPOST_REPORT_FILE': str(reports)},
                            stdout=subprocess.PIPE, stderr=hub_errors)
                    processes.append(hub)
                    ready, _, _ = select.select([hub.stdout], [], [], 3)
                    self.assertTrue(ready, 'hub did not start')
                    self.assertTrue(hub.stdout.readline().startswith(b'listening='))
                    return hub

                def report_ids():
                    if not reports.exists():
                        return set()
                    return {line.split()[0] for line in reports.read_text().splitlines()
                            if line.strip()}

                def scan(ticket):
                    gate.stdin.write((ticket + '\n').encode())
                    gate.stdin.flush()
                    ready, _, _ = select.select([gate.stdout], [], [], 3)
                    self.assertTrue(ready, decision_message(root, None) if not ready else None)
                    decision = gate.stdout.readline()
                    self.assertEqual(decision, b'ACCEPT\n',
                                     decision_message(root, decision)
                                     if decision != b'ACCEPT\n' else None)

                try:
                    hub = start_hub()
                    gate = subprocess.Popen(
                        [GATED, '--gate-id', 'gate1', '--hub',
                         f'127.0.0.1:{port}', str(ticket_file)],
                        env={**env, 'GATEPOST_OFFLINE_FILE': str(journal)},
                        stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                        stderr=errors, bufsize=0)
                    processes.append(gate)
                    stop(hub)
                    scan(tickets[0])
                    scan(tickets[1])
                    lines = journal.read_bytes().splitlines(keepends=True)
                    self.assertEqual(len(lines), 2)
                    initial_ids = {line.split()[0].decode() for line in lines}
                    hub = start_hub()
                    wait_for(lambda: initial_ids <= report_ids(),
                             'initial reports did not reach the hub')
                    # Allow the last RECORDED reply to advance the gate's offset.
                    time.sleep(1.1)
                    original = journal.stat()
                    if replaced:
                        replacement = root / 'replacement'
                        replacement.write_bytes(lines[0])
                        replacement.replace(journal)
                        self.assertNotEqual(journal.stat().st_ino, original.st_ino)
                    else:
                        os.truncate(journal, len(lines[0]))
                        self.assertEqual(journal.stat().st_ino, original.st_ino)
                    # Leave the shorter journal visible for a link-check tick,
                    # before appending enough bytes to reach the old offset.
                    time.sleep(1.2)
                    stop(hub)
                    scan(tickets[2])
                    new_id = journal.read_text().splitlines()[-1].split()[0]
                    self.assertNotIn(new_id, initial_ids)
                    hub = start_hub()
                    wait_for(lambda: new_id in report_ids(),
                             'new offline admission did not reach the hub')
                    reason = 'journal_replaced' if replaced else 'journal_shorter'
                    marker = f'event=offline_upload state=offset_reset reason={reason}'
                    log = (root / 'gate.stderr').read_text()
                    self.assertEqual(log.count(marker), 1, log)
                    self.assertEqual(len(reports.read_text().splitlines()), 3)
                finally:
                    for process in reversed(processes):
                        stop(process)

    def test_invalid_line_logs_once_per_offset(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            tickets = root / 'tickets.txt'
            tickets.write_text('GP-000000000001\nGP-000000000002\n')
            journal = root / 'gate.offline'
            first = 'a' * 32 + ' gate1 GP-000000000001\n'
            second = 'b' * 32 + ' gate1 GP-000000000002\n'
            journal.write_text(first)
            reports = root / 'hub.reports'
            errors = root / 'gate.stderr'
            with socket.socket() as peer:
                peer.bind(('127.0.0.1', 0))
                port = peer.getsockname()[1]
            env = {key: value for key, value in os.environ.items()
                   if not key.startswith('GATEPOST_')}
            processes = []
            with errors.open('wb') as log, (root / 'hub.stderr').open('ab') as hub_errors:
                try:
                    hub = subprocess.Popen(
                        [HUB, str(tickets), str(port), 'pool'],
                        env={**env, 'GATEPOST_REPORT_FILE': str(reports)},
                        stdout=subprocess.PIPE, stderr=hub_errors)
                    processes.append(hub)
                    ready, _, _ = select.select([hub.stdout], [], [], 3)
                    self.assertTrue(ready, 'hub did not start')
                    self.assertTrue(hub.stdout.readline().startswith(b'listening='))
                    gate = subprocess.Popen(
                        [GATED, '--gate-id', 'gate1', '--hub',
                         f'127.0.0.1:{port}', str(tickets)],
                        env={**env, 'GATEPOST_OFFLINE_FILE': str(journal)},
                        stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                        stderr=log, bufsize=0)
                    processes.append(gate)
                    wait_for(lambda: reports.exists() and first in reports.read_text(),
                             'initial report did not reach the hub')
                    with journal.open('a') as output:
                        output.write('invalid\n')
                    prefix = 'event=offline_upload state=failed reason=invalid_line offset='
                    first_error = prefix + str(len(first))
                    wait_for(lambda: first_error in errors.read_text(),
                             'invalid journal line was not logged')
                    time.sleep(2.2)
                    self.assertEqual(errors.read_text().count(first_error), 1)
                    # Repair the blocked record in place, then fail at a new offset.
                    with journal.open('r+b') as output:
                        output.seek(len(first))
                        output.write((second + 'invalid\n').encode())
                    second_error = prefix + str(len(first + second))
                    wait_for(lambda: second_error in errors.read_text(),
                             'invalid line at the next offset was not logged')
                    time.sleep(2.2)
                    text = errors.read_text()
                    self.assertEqual(text.count(first_error), 1)
                    self.assertEqual(text.count(second_error), 1)
                    self.assertEqual(reports.read_text().splitlines(),
                                     [first.strip(), second.strip()])
                finally:
                    for process in reversed(processes):
                        stop(process)

    def test_replaced(self):
        self.exercise(replaced=True)

    def test_unreadable_journal_recovers(self):
        # Neither failure depends on permissions, so both also work as root.
        for obstruction, error_name in [('symlink', 'ELOOP'), ('directory', 'EISDIR')]:
            with self.subTest(obstruction=obstruction), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                ticket = 'GP-000000000001'
                tickets = root / 'tickets.txt'
                tickets.write_text(ticket + '\n')
                journal = root / 'gate.offline'
                saved = root / 'saved.offline'
                reports = root / 'hub.reports'
                errors = root / 'gate.stderr'
                with socket.socket() as peer:
                    peer.bind(('127.0.0.1', 0))
                    port = peer.getsockname()[1]
                env = {key: value for key, value in os.environ.items()
                       if not key.startswith('GATEPOST_')}
                processes = []
                with errors.open('wb') as log:
                    try:
                        gate = subprocess.Popen(
                            [GATED, '--gate-id', 'gate1', '--hub',
                             f'127.0.0.1:{port}', str(tickets)],
                            env={**env, 'GATEPOST_OFFLINE_FILE': str(journal)},
                            stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                            stderr=log, bufsize=0)
                        processes.append(gate)
                        gate.stdin.write((ticket + '\n').encode())
                        gate.stdin.flush()
                        ready, _, _ = select.select([gate.stdout], [], [], 3)
                        self.assertTrue(ready, decision_message(root, None) if not ready else None)
                        decision = gate.stdout.readline()
                        self.assertEqual(decision, b'ACCEPT\n',
                                         decision_message(root, decision)
                                         if decision != b'ACCEPT\n' else None)
                        pending = journal.read_text()
                        journal.rename(saved)
                        if obstruction == 'symlink':
                            # fopen itself fails, even for root.
                            journal.symlink_to(journal.name)
                        else:
                            # On Linux fopen succeeds; fgets fails with EISDIR.
                            journal.mkdir()
                        with (root / 'hub.stderr').open('ab') as hub_errors:
                            hub = subprocess.Popen(
                                [HUB, str(tickets), str(port), 'pool'],
                                env={**env, 'GATEPOST_REPORT_FILE': str(reports)},
                                stdout=subprocess.PIPE, stderr=hub_errors)
                        processes.append(hub)
                        ready, _, _ = select.select([hub.stdout], [], [], 3)
                        self.assertTrue(ready, 'hub did not start')
                        self.assertTrue(hub.stdout.readline().startswith(b'listening='))
                        marker = ('event=offline_upload state=failed '
                                  f'reason=journal_unreadable errno={error_name} offset=0')
                        wait_for(lambda: marker in errors.read_text(),
                                 'unreadable journal was not logged with its errno name')
                        time.sleep(2.2)
                        failures = [line for line in errors.read_text().splitlines()
                                    if 'event=offline_upload state=failed' in line]
                        self.assertEqual(len(failures), 1, failures)
                        self.assertTrue(failures[0].endswith(marker), failures)
                        self.assertNotIn(str(journal), failures[0])
                        self.assertNotIn(ticket, failures[0])
                        self.assertFalse(reports.exists() and reports.read_text())
                        if obstruction == 'symlink':
                            journal.unlink()
                        else:
                            journal.rmdir()
                        # Changing the reason at offset zero must produce a new line.
                        journal.write_text('invalid\n')
                        invalid = 'event=offline_upload state=failed reason=invalid_line offset=0'
                        wait_for(lambda: invalid in errors.read_text(),
                                 'parse failure at the same offset was suppressed')
                        self.assertEqual(errors.read_text().count(marker), 1)
                        self.assertEqual(errors.read_text().count(invalid), 1)
                        saved.rename(journal)
                        wait_for(lambda: reports.exists() and pending in reports.read_text(),
                                 'pending report did not upload after journal recovery')
                        self.assertEqual(reports.read_text(), pending)
                    finally:
                        for process in reversed(processes):
                            stop(process)

    def test_truncated_in_place(self):
        self.exercise(replaced=False)


if __name__ == '__main__':
    unittest.main()
