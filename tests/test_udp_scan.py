#!/usr/bin/env python3
"""UDP datagram boundaries, gate sessions, and acknowledgement range."""
import socket
import struct
import subprocess
import sys
import threading
import time

PROGRAM = sys.argv[1]
ADDRESS = ('127.0.0.1', 7001)
def packet(seq, gate):
    return b'SCAN' + struct.pack('!I', seq) + gate.encode().ljust(16, b'\0')
def ack(peer):
    data, _ = peer.recvfrom(256)
    assert data[:4] == b'ACK!' and len(data) == 8
    return struct.unpack('!I', data[4:])[0]
def ack_packet(number):
    return b'ACK!' + struct.pack('!I', number)

def with_server(check):
    server = subprocess.Popen([PROGRAM, 'server'], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    try:
        assert server.stdout.readline().startswith(b'udp server')
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as first, \
                socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as second:
            first.settimeout(.3); second.settimeout(.3)
            check(first, second)
    finally:
        server.terminate(); server.wait(timeout=3)

def datagram_boundaries(first, second):
    first.sendto(packet(1, 'gate1') + b'extra', ADDRESS)
    try: first.recvfrom(256)
    except socket.timeout: pass
    else: raise AssertionError('oversized datagram was accepted')
    first.sendto(packet(1, 'gate1') + b'x' * 300, ADDRESS)
    try: first.recvfrom(256)
    except socket.timeout: pass
    else: raise AssertionError('truncated datagram was accepted')

def gate_sessions(first, second):
    first.sendto(packet(1, 'gate1'), ADDRESS); assert ack(first) == 1
    first.sendto(packet(1, 'gate2'), ADDRESS); assert ack(first) == 1
    second.sendto(packet(1, 'gate2'), ADDRESS); assert ack(second) == 1
    first.sendto(packet(3, 'gate1'), ADDRESS)
    assert ack(first) == 1, 'a new source port reset the window of gate1'
    second.sendto(packet(2, 'gate2'), ADDRESS); assert ack(second) == 2
    first.sendto(packet(2, 'gate1'), ADDRESS); assert ack(first) == 3

def acknowledgement_range():
    # Two packets through a window of one: the client may send packet 2 only after packet 1
    # is acknowledged. A server answering ACK 2 to packet 1 acknowledges a packet never sent.
    spoof = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    spoof.bind(ADDRESS); spoof.settimeout(3)
    seen = []
    def answer():
        data, address = spoof.recvfrom(256)
        seen.append(struct.unpack('!I', data[4:8])[0])
        spoof.sendto(ack_packet(2), address)
        time.sleep(.15)
        spoof.sendto(ack_packet(1), address)
        spoof.sendto(ack_packet(2), address)
        spoof.settimeout(.3)
        try:
            while True:
                data, _ = spoof.recvfrom(256)
                seen.append(struct.unpack('!I', data[4:8])[0])
        except socket.timeout:
            pass
    thread = threading.Thread(target=answer)
    thread.start()
    try:
        result = subprocess.run([PROGRAM, 'client', '127.0.0.1', '2', '1'],
                                capture_output=True, text=True, timeout=3)
    finally:
        thread.join(timeout=3); spoof.close()
    assert result.returncode == 0 and 'delivered=2' in result.stdout, result
    assert 2 in seen, f'client accepted ACK 2 before sending packet 2: {result.stdout.strip()}'

failures = []
for name, run in (('datagram_boundaries', lambda: with_server(datagram_boundaries)),
                  ('gate_sessions', lambda: with_server(gate_sessions)),
                  ('acknowledgement_range', acknowledgement_range)):
    try:
        run()
    except (AssertionError, OSError) as problem:
        failures.append(name)
        print(f'FAIL {name}: {type(problem).__name__}: {problem}', file=sys.stderr)
sys.exit(1 if failures else 0)
