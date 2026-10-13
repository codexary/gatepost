#!/usr/bin/env python3
"""Offline gates durably report admissions after a hub restart."""
import os
from pathlib import Path
import select
import socket
import struct
import subprocess
import sys
import tempfile
import time

GATED, HUB = sys.argv[1:]

def free_port():
    with socket.socket() as peer:
        peer.bind(('127.0.0.1', 0))
        return peer.getsockname()[1]

def status():
    with socket.create_connection(('127.0.0.1', 8081), timeout=.5) as peer:
        peer.sendall(b'GET /status HTTP/1.1\r\nHost: hub.venue.lan\r\n\r\n')
        answer = b''
        while chunk := peer.recv(1024): answer += chunk
    return answer.split(b'\r\n\r\n', 1)[1]

def start_hub(tickets, port, report_path):
    env = os.environ.copy()
    env['GATEPOST_STATUS'] = '1'
    env['GATEPOST_REPORT_FILE'] = str(report_path)
    with (report_path.parent / 'hub.stderr').open('ab') as errors:
        process = subprocess.Popen([HUB, str(tickets), str(port), 'pool'], env=env,
                                   stdout=subprocess.PIPE, stderr=errors)
    assert process.stdout.readline().startswith(b'listening=')
    for _ in range(100):
        try: status(); break
        except OSError: time.sleep(.02)
    return process

def decision_message(errors, decision):
    received = 'nothing read before timeout' if decision is None else repr(decision)
    return (f'decision={received}; gate stderr={errors.read_bytes()!r}; '
            f'hub stderr={(errors.parent / "hub.stderr").read_bytes()!r}')

def scan(gate, ticket, errors):
    gate.stdin.write((ticket + '\n').encode()); gate.stdin.flush()
    ready, _, _ = select.select([gate.stdout], [], [], 3)
    assert ready, decision_message(errors, None)
    decision = gate.stdout.readline()
    assert decision == b'ACCEPT\n', decision_message(errors, decision)

def report(port, payload):
    with socket.create_connection(('127.0.0.1', port), timeout=2) as peer:
        peer.sendall(b'GTP1' + struct.pack('!BBHII', 2, 9, 0, len(payload), 9) + payload)
        def exact(size):
            data = b''
            while len(data) < size:
                chunk = peer.recv(size - len(data))
                assert chunk, 'truncated report reply'
                data += chunk
            return data
        head = exact(16)
        return head[5], exact(struct.unpack('!I', head[8:12])[0])

with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    ticket = 'GP-000000000001'
    hub_tickets = root / 'hub.txt'; hub_tickets.write_text(ticket + '\n')
    report_path = root / 'hub.reports'
    port = free_port()
    hub = start_hub(hub_tickets, port, report_path)
    gates = []
    gate_logs = {}
    try:
        for index in (1, 2):
            local = root / f'gate{index}.txt'; local.write_text(ticket + '\n')
            env = os.environ.copy()
            env['GATEPOST_OFFLINE_FILE'] = str(root / f'gate{index}.offline')
            errors = root / f'gate{index}.stderr'
            with errors.open('wb') as log:
                gate = subprocess.Popen([GATED, '--gate-id', f'gate{index}', '--hub',
                                         f'127.0.0.1:{port}', str(local)], env=env,
                                        stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                        stderr=log, bufsize=0)
            gates.append(gate)
            gate_logs[gate] = errors
        hub.terminate(); hub.wait(timeout=3)
        for gate in gates: scan(gate, ticket, gate_logs[gate])
        for index in (1, 2):
            lines = (root / f'gate{index}.offline').read_text().splitlines()
            assert len(lines) == 1 and ticket in lines[0]
        hub = start_hub(hub_tickets, port, report_path)
        for _ in range(100):
            if b'"offline_duplicates":1' in status(): break
            time.sleep(.1)
        else: raise AssertionError(status())
        lines = report_path.read_text().splitlines()
        assert len(lines) == 2 and len({line.split()[0] for line in lines}) == 2
        hub.terminate(); hub.wait(timeout=3)
        hub = start_hub(hub_tickets, port, report_path)
        assert b'"offline_duplicates":1' in status()
        first = lines[0].encode()
        with socket.create_connection(('127.0.0.1', port), timeout=2) as peer:
            peer.sendall(b'GTP1' + struct.pack('!BBHII', 2, 9, 0, len(first), 7) + first)
            head = peer.recv(16)
            while len(head) < 16: head += peer.recv(16 - len(head))
            length = struct.unpack('!I', head[8:12])[0]
            body = peer.recv(length)
            assert head[5] == 10 and body == b'RECORDED'
        assert len(report_path.read_text().splitlines()) == 2
        # Model an append that reached disk before the in-memory index update.
        fresh = 'f' * 32 + ' gate3 ' + ticket
        with report_path.open('a') as durable:
            durable.write(fresh + '\n')
            durable.flush()
            os.fsync(durable.fileno())
        with socket.create_connection(('127.0.0.1', port), timeout=2) as peer:
            payload = fresh.encode()
            peer.sendall(b'GTP1' + struct.pack('!BBHII', 2, 9, 0, len(payload), 8) + payload)
            head = peer.recv(16)
            while len(head) < 16: head += peer.recv(16 - len(head))
            length = struct.unpack('!I', head[8:12])[0]
            body = peer.recv(length)
            assert head[5] == 10 and body == b'RECORDED'
        assert report_path.read_text().splitlines().count(fresh) == 1
        long_barcode = 'X' * 511
        long_gate = 'g' * 63
        long_report = 'a' * 32 + ' ' + long_gate + ' ' + long_barcode
        assert report(port, long_report.encode()) == (10, b'RECORDED')
        assert report(port, long_report.encode()) == (10, b'RECORDED')
        assert report(port, (long_report + 'X').encode())[0] == 127
        assert report_path.read_text().splitlines().count(long_report) == 1
        hub.terminate(); hub.wait(timeout=3)
        hub = start_hub(hub_tickets, port, report_path)
        assert report(port, long_report.encode()) == (10, b'RECORDED')
        assert report_path.read_text().splitlines().count(long_report) == 1
        durable_report = 'b' * 32 + ' ' + long_gate + ' ' + long_barcode
        with report_path.open('a') as durable:
            durable.write(durable_report + '\n')
            durable.flush()
            os.fsync(durable.fileno())
        assert report(port, durable_report.encode()) == (10, b'RECORDED')
        assert report_path.read_text().splitlines().count(durable_report) == 1

        # A seeded journal exercises restoration and the real report upload path.
        local = root / 'long.txt'; local.write_text(long_barcode + '\n')
        journal = root / 'long.offline'
        pending = 'c' * 32 + ' ' + long_gate + ' ' + long_barcode
        journal.write_text(pending + '\n')
        env = os.environ.copy(); env['GATEPOST_OFFLINE_FILE'] = str(journal)
        errors = root / 'long.stderr'
        with errors.open('wb') as log:
            gate = subprocess.Popen([GATED, '--gate-id', long_gate, '--hub',
                                     f'127.0.0.1:{port}', str(local)], env=env,
                                    stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                    stderr=log, bufsize=0)
        gates.append(gate)
        for _ in range(100):
            if pending in report_path.read_text().splitlines(): break
            time.sleep(.1)
        else: raise AssertionError('maximum-length journal was not uploaded')
        gate.stdin.write((long_barcode + '\n').encode()); gate.stdin.flush()
        ready, _, _ = select.select([gate.stdout], [], [], 3)
        decision = gate.stdout.readline() if ready else None
        assert ready and decision == b'REJECT\n', decision_message(errors, decision)
    finally:
        for gate in gates:
            if gate.poll() is None:
                gate.terminate(); gate.communicate(timeout=3)
        if hub.poll() is None:
            hub.terminate(); hub.wait(timeout=3)
