#!/usr/bin/env python3
"""Count a reset ticket download separately from a complete one."""
import os
from pathlib import Path
import re
import socket
import struct
import subprocess
import sys
import tempfile
import time


SOURCE = Path(__file__).resolve().parents[1]
ADDRESS = ('127.0.0.1', 8081)
TICKETS = b'GET /tickets HTTP/1.1\r\nHost: 127.0.0.1:8081\r\n\r\n'
METRICS = b'GET /metrics HTTP/1.1\r\nHost: 127.0.0.1:8081\r\n\r\n'
SERIES = re.compile(r'gatepost_http_requests_total\{route="tickets",status="([^"]+)"\} (\d+)')
LIST_SIZE = 200000


class SetupError(Exception):
    pass


def free_port():
    with socket.socket() as peer:
        peer.bind(('127.0.0.1', 0))
        return peer.getsockname()[1]


def read_reply(request):
    with socket.create_connection(ADDRESS, timeout=5) as peer:
        peer.settimeout(10)
        peer.sendall(request)
        response = bytearray()
        while block := peer.recv(65536):
            response.extend(block)
    if b'\r\n\r\n' not in response:
        raise SetupError('HTTP reply has no complete headers')
    return bytes(response).split(b'\r\n\r\n', 1)


def content_length(head):
    if not head.startswith(b'HTTP/1.1 200 '):
        raise SetupError(f'expected HTTP 200, saw {head.splitlines()[:1]!r}')
    fields = [line.split(b':', 1)[1].strip() for line in head.split(b'\r\n')[1:]
              if line.lower().startswith(b'content-length:')]
    if len(fields) != 1 or not fields[0].isdigit():
        raise SetupError(f'expected one numeric Content-Length, saw {fields!r}')
    return int(fields[0])


def ticket_counts():
    head, body = read_reply(METRICS)
    if content_length(head) != len(body):
        raise SetupError('incomplete metrics reply')
    counts = {}
    for line in body.decode('utf-8').splitlines():
        match = SERIES.fullmatch(line)
        if match:
            status, value = match.groups()
            if status in counts:
                raise SetupError(f'duplicate tickets series for {status}')
            counts[status] = int(value)
    if not counts:
        raise SetupError('metrics reply has no tickets series')
    return counts


def abort_download(expected_length):
    with socket.socket() as peer:
        peer.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4096)
        peer.settimeout(10)
        peer.connect(ADDRESS)
        peer.sendall(TICKETS)
        received = bytearray()
        while b'\r\n\r\n' not in received:
            block = peer.recv(4096)
            if not block:
                raise SetupError('ticket reply ended before its headers')
            received.extend(block)
            if len(received) > 65536:
                raise SetupError('ticket reply headers are too large')
        head, body = bytes(received).split(b'\r\n\r\n', 1)
        if content_length(head) != expected_length:
            raise SetupError('aborted reply has a different Content-Length')
        time.sleep(.5)
        peer.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack('ii', 1, 0))
    if len(body) >= expected_length // 4:
        raise SetupError(f'aborted client received too much body: {len(body)} bytes')
    return len(body)


def deltas(before, after):
    return {status: after.get(status, 0) - before.get(status, 0)
            for status in sorted(before.keys() | after.keys())}


def classify(changes, incomplete_exists, alive):
    if not alive:
        return 'unexpected'
    other = any(value != 0 for status, value in changes.items()
                if status not in ('200', 'incomplete'))
    if not other and changes.get('200') == 1 and incomplete_exists and changes.get('incomplete') == 1:
        return 'pass'
    if not other and changes.get('200') == 2 and not incomplete_exists:
        return 'fails as today'
    return 'unexpected'


def main(binary):
    with tempfile.TemporaryDirectory() as directory:
        work = Path(directory)
        tickets = work / 'tickets.txt'
        subprocess.run([sys.executable, str(SOURCE / 'tools/gen_tickets.py'),
                        str(LIST_SIZE), str(tickets)], check=True, timeout=20)
        keys = work / 'keys'
        keys.mkdir()
        environment = {key: value for key, value in os.environ.items()
                       if not key.startswith('GATEPOST_')}
        environment.update(GATEPOST_STATUS='1', GATEPOST_MAC_KEY_DIR=str(keys),
                           GATEPOST_REPORT_FILE=str(work / 'reports'),
                           GATEPOST_OFFLINE_FILE=str(work / 'offline'))
        hub = subprocess.Popen([binary, str(tickets), str(free_port()), 'pool'],
                               env=environment, stdout=subprocess.DEVNULL,
                               stderr=subprocess.PIPE)
        try:
            for _ in range(100):
                if hub.poll() is not None:
                    raise SetupError(f'hub did not start with {LIST_SIZE} tickets: exit {hub.returncode}')
                try:
                    with socket.create_connection(ADDRESS, timeout=.1):
                        break
                except OSError:
                    time.sleep(.02)
            else:
                raise SetupError(f'HTTP listener did not start with {LIST_SIZE} tickets')

            before = ticket_counts()
            head, body = read_reply(TICKETS)
            length = content_length(head)
            if len(body) != length or length < 2_000_000:
                raise SetupError(f'complete download has {len(body)} of {length} bytes')
            aborted_bytes = abort_download(length)

            deadline = time.monotonic() + 5
            after = before
            poll_error = None
            while True:
                try:
                    after = ticket_counts()
                except (SetupError, OSError) as exc:
                    if hub.poll() is None:
                        raise
                    poll_error = f'metrics unavailable after hub exit: {exc}'
                    break
                changes = deltas(before, after)
                if sum(changes.values()) >= 2 or time.monotonic() >= deadline:
                    break
                time.sleep(.05)
            changes = deltas(before, after)
            alive = hub.poll() is None
            outcome = classify(changes, 'incomplete' in after, alive)
            print(f'list size: {LIST_SIZE} tickets ({tickets.stat().st_size} bytes)')
            print(f'Content-Length: {length}')
            print(f'aborted client body bytes: {aborted_bytes}')
            print(f'tickets deltas: {changes}')
            print(f'case: {outcome}: hub_alive={alive}' +
                  (f'; {poll_error}' if poll_error else ''))
            if outcome == 'fails as today':
                print('result: an aborted ticket reply is counted as 200')
                return 1
            if outcome == 'pass':
                print('result: an aborted ticket reply is counted as incomplete')
                return 0
            print('result: mixed')
            return 1
        finally:
            if hub.poll() is None:
                hub.terminate()
            try:
                hub.communicate(timeout=3)
            except subprocess.TimeoutExpired:
                hub.kill()
                hub.communicate(timeout=3)


if __name__ == '__main__':
    try:
        if len(sys.argv) != 2:
            raise SetupError('usage: test_ticket_reply_count.py <gate-hub-test>')
        sys.exit(main(os.path.abspath(sys.argv[1])))
    except (SetupError, OSError, subprocess.SubprocessError) as exc:
        print(f'error: {exc}', flush=True)
        sys.exit(2)
