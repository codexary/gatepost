#!/usr/bin/env python3
"""One status client that stalls cannot hold the hub's HTTP listener for long.

Three clients each hold a connection while another client asks for /status:
a silent client sends nothing; a stalled reader asks for the ticket list and reads nothing;
a slow reader takes what has arrived every 1.5 seconds, so each send by the hub completes
within two seconds. The hub must cut the first two after the two-second step and the third at the
ten-second connection deadline, and /status must answer once each one is cut. A client that
then reads the whole list must still get all of it: the deadlines must not cut a normal download.
"""
import os
from pathlib import Path
import re
import socket
import subprocess
import sys
import tempfile
import threading
import time

HUB = sys.argv[1]
STATUS = b'GET /status HTTP/1.1\r\nHost: hub.venue.lan\r\n\r\n'
TICKETS = b'GET /tickets HTTP/1.1\r\nHost: hub.venue.lan\r\n\r\n'


def status_reply(timeout):
    """Ask for /status; return (first line, seconds waited), or (None, seconds) on no reply."""
    started = time.monotonic()
    try:
        with socket.create_connection(('127.0.0.1', 8081), timeout=timeout) as peer:
            peer.sendall(STATUS)
            head = peer.recv(64)
    except socket.timeout:
        return None, time.monotonic() - started
    return head.split(b'\r\n')[0].decode(), time.monotonic() - started


def small_window_client():
    peer = socket.socket()
    peer.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4096)
    peer.connect(('127.0.0.1', 8081))
    return peer


def read_slowly(peer, stop):
    """Every 1.5 seconds take what has arrived (at most one receive buffer), so each send by the
    hub completes within two seconds while the whole list would take more than a minute."""
    while not stop.wait(1.5):
        try:
            if not peer.recv(1 << 20, socket.MSG_DONTWAIT):
                return
        except BlockingIOError:
            continue
        except OSError:
            return


with tempfile.TemporaryDirectory() as directory:
    tickets = Path(directory) / 'tickets.txt'
    # About 16 MB, far more than the hub's send buffer and the client's receive buffer hold.
    tickets.write_text(''.join(f'GP-{number:012d}\n' for number in range(1, 1_000_001)))
    environment = os.environ.copy()
    environment['GATEPOST_STATUS'] = '1'
    with socket.socket() as reserved:
        reserved.bind(('127.0.0.1', 0))
        port = reserved.getsockname()[1]
    hub = subprocess.Popen([HUB, str(tickets), str(port), 'pool'], env=environment,
                           stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    failures = []
    try:
        assert hub.stdout.readline().startswith(b'listening=')
        for _ in range(100):
            line, _ = status_reply(1)
            if line:
                break
            time.sleep(.05)
        assert line == 'HTTP/1.1 200 OK', line

        silent = socket.create_connection(('127.0.0.1', 8081))
        time.sleep(.2)
        line, waited = status_reply(5)
        print(f'silent_client status={line} waited_s={waited:.1f}')
        if line != 'HTTP/1.1 200 OK' or waited > 3:
            failures.append('a silent client held the listener')
        silent.close()

        stalled = small_window_client()
        stalled.sendall(TICKETS)
        time.sleep(.5)
        line, waited = status_reply(8)
        print(f'stalled_reader status={line} waited_s={waited:.1f}')
        # A partial write is progress and starts a new two-second step. A kernel that takes part
        # of the blocked send lets this reader hold the listener for two steps, not one.
        if line != 'HTTP/1.1 200 OK' or waited > 5:
            failures.append('a client that stopped reading held the listener')
        stalled.close()

        slow = socket.socket()
        # A fixed buffer keeps the window, and so what each round can take, the same on every kernel.
        slow.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 131072)
        slow.connect(('127.0.0.1', 8081))
        slow.sendall(TICKETS)
        stop = threading.Event()
        reader = threading.Thread(target=read_slowly, args=(slow, stop))
        reader.start()
        time.sleep(.5)
        line, waited = status_reply(15)
        print(f'slow_reader status={line} waited_s={waited:.1f}')
        # The slow reader connected 0.5 seconds before the request, so its ten seconds end
        # about 9.5 seconds into the wait.
        if line != 'HTTP/1.1 200 OK' or not 8 <= waited <= 11:
            failures.append('a slow reader was not cut at the connection deadline')
        stop.set()
        reader.join()
        slow.close()

        started = time.monotonic()
        with socket.create_connection(('127.0.0.1', 8081), timeout=10) as normal:
            normal.sendall(TICKETS)
            response = bytearray()
            while block := normal.recv(1 << 20):
                response.extend(block)
        head, _, body = bytes(response).partition(b'\r\n\r\n')
        length = int(re.search(rb'Content-Length: (\d+)', head).group(1))
        first = head.split(b'\r\n')[0].decode()
        print(f'normal_client status={first} content_length={length} received={len(body)} '
              f'seconds={time.monotonic() - started:.1f}')
        if first != 'HTTP/1.1 200 OK' or length != tickets.stat().st_size or len(body) != length:
            failures.append('a normal download did not get the whole list')
    finally:
        hub.terminate()
        _, log = hub.communicate(timeout=5)
    held = [int(ms) for ms in re.findall(rb'event=status_client state=timeout .*held_ms=(\d+)', log)]
    print(f'hub_timeout_events={len(held)} held_s=' + ','.join(f'{ms / 1000:.1f}' for ms in held))
    if len(held) != 3 or not 9.5 <= held[-1] / 1000 <= 10.5:
        failures.append(f'expected 3 status_client timeouts, the last at 10 s, saw {held}')
    assert not failures, failures
