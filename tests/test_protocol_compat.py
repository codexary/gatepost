#!/usr/bin/env python3
"""Framed RPC, bounded reply cache, and old line gate compatibility."""
import os
from pathlib import Path
import socket
import struct
import subprocess
import sys
import tempfile
import time

HUB = sys.argv[1]

def free_port():
    with socket.socket() as peer:
        peer.bind(('127.0.0.1', 0))
        return peer.getsockname()[1]

def exact(peer, count):
    data = b''
    while len(data) < count:
        chunk = peer.recv(count - len(data))
        if not chunk: raise AssertionError('truncated frame')
        data += chunk
    return data

def rpc(peer, kind, number, payload=b''):
    peer.sendall(b'GTP1' + struct.pack('!BBHII', 2, kind, 0, len(payload), number) + payload)
    header = exact(peer, 16)
    assert header[:4] == b'GTP1' and header[4] == 2
    version, reply_kind, reserved, length, reply_id = struct.unpack('!BBHII', header[4:])
    assert not reserved and reply_id == number
    return reply_kind, exact(peer, length)

with tempfile.TemporaryDirectory() as directory:
    tickets = Path(directory) / 'tickets.txt'
    tickets.write_text('GP-000000000001\nGP-000000000002\nGP-000000000003\n')
    port = free_port()
    env = os.environ.copy(); env['GATEPOST_STATUS'] = '1'
    hub = subprocess.Popen([HUB, str(tickets), str(port), 'pool'], env=env,
                           stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    try:
        assert hub.stdout.readline().startswith(b'listening=')
        with socket.create_connection(('127.0.0.1', port), timeout=2) as peer:
            peer.sendall(b'SCAN GP-000000000001\n')
            assert peer.recv(32) == b'ACCEPT\n'
        with socket.create_connection(('127.0.0.1', port), timeout=2) as peer:
            assert rpc(peer, 3, 41, b'GP-000000000002') == (4, b'ACCEPT')
            kind, body = rpc(peer, 5, 42)
            assert kind == 6 and body.startswith(b'scans=')
            assert rpc(peer, 3, 41, b'GP-000000000002') == (4, b'ACCEPT')
            kind, body = rpc(peer, 3, 41, b'GP-000000000003')
            assert kind == 127 and b'reused' in body
            kind, body = rpc(peer, 5, 43, b'x')
            assert kind == 127 and b'empty' in body
        with socket.create_connection(('127.0.0.1', port), timeout=2) as peer:
            peer.sendall(b'SCAN GP-000000000002\n')
            assert peer.recv(32) == b'REJECT\n'
        with socket.create_connection(('127.0.0.1', 8081), timeout=2) as peer:
            peer.sendall(b'GET /status HTTP/1.1\r\nHost: hub.venue.lan\r\n\r\n')
            status = b''
            while chunk := peer.recv(1024): status += chunk
            assert b'"legacy_connections":2' in status, status
    finally:
        hub.terminate(); hub.wait(timeout=3)
