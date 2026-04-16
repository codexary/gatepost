#!/usr/bin/env python3
"""Drive simultaneous scans through two real gates and one loopback hub."""
import argparse
import select
import socket
import subprocess
import tempfile
import threading
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument('hub', help='path to gate-hub binary')
parser.add_argument('gate', help='path to gated binary')
parser.add_argument('expected', choices=['defect', 'fixed'])
parser.add_argument('--tries', type=int, default=200)
args = parser.parse_args()

with tempfile.TemporaryDirectory() as directory:
    tickets = Path(directory) / 'tickets.txt'
    tickets.write_text('GP-000000000000\n')
    doubles = 0
    for attempt in range(1, args.tries + 1):
        with socket.socket() as reserved:
            reserved.bind(('127.0.0.1', 0))
            port = reserved.getsockname()[1]
        hub = subprocess.Popen([args.hub, str(tickets), str(port), 'pool'],
                               stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        gates = []
        try:
            assert hub.stdout.readline().startswith(b'listening='), 'hub did not start'
            for gate_id in (1, 2):
                gates.append(subprocess.Popen(
                    [args.gate, '--gate-id', f'gate-{gate_id}', '--hub',
                     f'127.0.0.1:{port}', str(tickets)], stdin=subprocess.PIPE,
                    stdout=subprocess.PIPE, stderr=subprocess.PIPE, bufsize=0))
            start = threading.Barrier(3)
            def send(gate):
                start.wait()
                gate.stdin.write(b'GP-000000000000\n')
                gate.stdin.flush()
            threads = [threading.Thread(target=send, args=(gate,)) for gate in gates]
            for thread in threads:
                thread.start()
            start.wait()
            for thread in threads:
                thread.join()
            answers = []
            for gate in gates:
                ready, _, _ = select.select([gate.stdout], [], [], 5)
                assert ready, 'gate response timed out'
                answers.append(gate.stdout.readline().strip())
            for gate in gates:
                gate.terminate()
                _, error = gate.communicate(timeout=5)
                assert b'hub unavailable' not in error, 'offline fallback invalidates race check'
            accepted = answers.count(b'ACCEPT')
            assert all(answer in (b'ACCEPT', b'REJECT') for answer in answers), answers
            doubles += accepted == 2
            if args.expected == 'fixed':
                assert accepted == 1, f'attempt {attempt}: {answers}'
            elif doubles:
                print(f'attempts={attempt} double_accepts={doubles} expected=defect')
                break
        finally:
            for gate in gates:
                if gate.poll() is None:
                    gate.terminate()
                    gate.communicate(timeout=5)
            hub.terminate()
            hub.communicate(timeout=5)
    if args.expected == 'defect':
        assert doubles, f'no double admission in {args.tries} tries'
    else:
        print(f'attempts={args.tries} double_accepts=0 expected=fixed')
