#!/usr/bin/env python3
"""Eight incomplete probes must not starve a valid gate scan."""
from pathlib import Path
import socket
import struct
import subprocess
import sys
import tempfile
import time

HUB = sys.argv[1]

def exact(peer, length):
    chunks = bytearray()
    while len(chunks) < length:
        block = peer.recv(length - len(chunks))
        assert block, 'truncated gate reply'
        chunks.extend(block)
    return bytes(chunks)

with tempfile.TemporaryDirectory() as directory:
    tickets = Path(directory) / 'tickets.txt'
    tickets.write_text('GP-000000000001\n')
    with socket.socket() as reserved:
        reserved.bind(('127.0.0.1', 0))
        port = reserved.getsockname()[1]
    hub = subprocess.Popen([HUB, str(tickets), str(port), 'pool'],
                           stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    stalled = []
    try:
        assert hub.stdout.readline().startswith(b'listening=')
        for _ in range(8):
            peer = socket.create_connection(('127.0.0.1', port), timeout=1)
            peer.settimeout(1)
            peer.sendall(b'GT')
            stalled.append(peer)
        time.sleep(.02)
        started = time.monotonic()
        with socket.create_connection(('127.0.0.1', port), timeout=1) as gate:
            gate.settimeout(.3)
            payload = b'GP-000000000001'
            frame = b'GTP1' + struct.pack('!BBHII', 2, 3, 0, len(payload), 1) + payload
            gate.sendall(frame)
            header = exact(gate, 16)
            answer = exact(gate, struct.unpack('!I', header[8:12])[0])
            elapsed = time.monotonic() - started
            assert header.startswith(b'GTP1') and header[5] == 4 and answer == b'ACCEPT'
            assert elapsed < .3, elapsed
        for peer in stalled:
            try:
                assert peer.recv(1) == b'', 'incomplete protocol probe stayed open'
            except ConnectionResetError:
                pass
        assert time.monotonic() - started < .3, 'stalled peers outlived the scan deadline'
        print(f'ninth gate answered in {elapsed * 1000:.1f} ms; eight stalled peers closed')
    finally:
        for peer in stalled:
            peer.close()
        hub.terminate()
        hub.communicate(timeout=3)
