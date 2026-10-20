#!/usr/bin/env python3
"""Run two gates, show a shared decision, then demonstrate offline admission."""
import os
import re
import select
import socket
import subprocess
import sys
import tempfile
import time
from pathlib import Path


def answer(gate, ticket):
    gate.stdin.write((ticket + '\n').encode())
    gate.stdin.flush()
    ready, _, _ = select.select([gate.stdout], [], [], 3)
    if not ready:
        raise RuntimeError('gate did not answer')
    return gate.stdout.readline().decode().strip()



def wait_for_closes(hub):
    """Let the hub finish writing both connection records before shutdown."""
    deadline = time.monotonic() + 3
    log = b''
    while log.count(b'event=connection_close ') < 2:
        ready, _, _ = select.select([hub.stderr], [], [],
                                    max(0, deadline - time.monotonic()))
        if not ready:
            raise RuntimeError('hub did not log both closed connections')
        log += os.read(hub.stderr.fileno(), 4096)
    return log


def stop(process):
    if process.poll() is None:
        process.terminate()
    return process.communicate(timeout=5)


def main():
    gated, hub_binary = (sys.argv[1:] if len(sys.argv) > 1 else
                         ['build/debug/gated-test', 'build/debug/gate-hub-test'])
    environment = {name: value for name, value in os.environ.items()
                   if not name.startswith('GATEPOST_TLS_')}
    with tempfile.TemporaryDirectory() as directory:
        tickets = Path(directory) / 'tickets.txt'
        tickets.write_text('GP-000000000000\nGP-000000000001\n', encoding='ascii')
        with socket.socket() as reservation:
            reservation.bind(('127.0.0.1', 0))
            port = reservation.getsockname()[1]
        hub = subprocess.Popen([hub_binary, str(tickets), str(port), 'pool'],
                               stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                               env=environment)
        gates = []
        try:
            if not hub.stdout.readline().startswith(b'listening='):
                raise RuntimeError('hub failed to start')
            for name in ('north', 'south'):
                gates.append(subprocess.Popen(
                    [gated, '--gate-id', name, '--hub', f'127.0.0.1:{port}', str(tickets)],
                    stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                    bufsize=0, env=environment))
            first = answer(gates[0], 'GP-000000000000')
            second = answer(gates[1], 'GP-000000000000')
            print(f'north: {first}')
            print(f'south: {second}')
            early_hub_log = wait_for_closes(hub)
            _, remaining_hub_log = stop(hub)
            hub_log = early_hub_log + remaining_hub_log
            offline = answer(gates[0], 'GP-000000000001')
            print(f'north, hub stopped: {offline}')
            _, north_log = stop(gates[0])
            _, south_log = stop(gates[1])
            hub_lines = hub_log.decode().splitlines()
            north_lines = north_log.decode().splitlines()
            south_lines = south_log.decode().splitlines()
            assert [first, second, offline] == ['ACCEPT', 'REJECT', 'ACCEPT']
            assert len([line for line in hub_lines if 'event=scan ' in line]) == 2
            scan_lines = [line for line in hub_lines if 'event=scan ' in line]
            for line in scan_lines:
                assert re.fullmatch(
                    r'time=\d+ level=INFO event=scan gate=(north|south) '
                    r'ticket=GP-000000000000 result=(ACCEPT|REJECT) decision_us=\d+',
                    line), line
            for line in hub_lines:
                if 'event=connection_' in line:
                    assert re.fullmatch(
                        r'time=\d+ level=INFO event=connection_(open|close) '
                        r'gate=(unknown|north|south) peer=127\.0\.0\.1:\d+', line), line
            assert any('gate=north' in line and 'result=ACCEPT' in line for line in hub_lines)
            assert any('gate=south' in line and 'result=REJECT' in line for line in hub_lines)
            opens = [line for line in hub_lines if 'event=connection_open ' in line]
            closes = [line for line in hub_lines if 'event=connection_close ' in line]
            assert len(opens) >= 2
            assert len(closes) >= 2
            assert sum('state=online' in line for line in north_lines) == 1
            for line in north_lines + south_lines:
                if 'event=hub_link' in line:
                    assert re.fullmatch(
                        r'time=\d+ level=(INFO|WARN) event=hub_link '
                        r'gate=(north|south) state=(online|offline)( reason=refused)?',
                        line), line
            assert sum('state=online' in line for line in south_lines) == 1
            assert sum('state=offline reason=refused' in line for line in north_lines) == 1
            for line in hub_lines + north_lines + south_lines:
                if 'event=scan ' in line or 'event=connection_' in line or 'event=hub_link ' in line:
                    print(line)
        finally:
            for gate in gates:
                if gate.poll() is None:
                    stop(gate)
            if hub.poll() is None:
                stop(hub)


if __name__ == '__main__':
    main()
