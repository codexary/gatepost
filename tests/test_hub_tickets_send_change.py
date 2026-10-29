#!/usr/bin/env python3
"""Changing the source during a ticket reply must not change its body."""

from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import time

from hub_ticket_support import (SetupError, keys, metric, metrics, running_hub,
                                sign_range, sign_rows)

MIB = 1024 * 1024
STATUS = ('127.0.0.1', 8081)
REQUEST = b'GET /tickets HTTP/1.1\r\nHost: 127.0.0.1:8081\r\n\r\n'
COUNT_200 = 'gatepost_http_requests_total{route="tickets",status="200"}'
COUNT_INCOMPLETE = 'gatepost_http_requests_total{route="tickets",status="incomplete"}'


def wmem_max():
    try:
        numbers = Path('/proc/sys/net/ipv4/tcp_wmem').read_text().split()
        if len(numbers) != 3 or int(numbers[2]) <= 0:
            raise ValueError('invalid tcp_wmem')
        return int(numbers[2])
    except (OSError, ValueError):
        return 4 * MIB


def tcp_tx_queue(client_port):
    try:
        table = Path('/proc/net/tcp').read_text().splitlines()[1:]
    except OSError as exc:
        raise SetupError(f'/proc/net/tcp is unavailable: {exc}') from exc
    for row in table:
        fields = row.split()
        if len(fields) < 5:
            continue
        try:
            local_port = int(fields[1].split(':')[1], 16)
            remote_port = int(fields[2].split(':')[1], 16)
            if local_port == 8081 and remote_port == client_port and fields[3] == '01':
                return int(fields[4].split(':')[0], 16)
        except (IndexError, ValueError):
            continue
    return None


def wait_blocked(client_port):
    deadline = time.monotonic() + 1
    last = None
    stable = 0
    while time.monotonic() < deadline:
        queued = tcp_tx_queue(client_port)
        stable = stable + 1 if queued is not None and queued > 0 and queued == last else 1
        if queued is None or queued == 0:
            stable = 0
        if stable >= 3:
            return
        last = queued
        time.sleep(.1)
    raise SetupError('hub send did not block with a stable nonzero TCP tx_queue')


def read_headers(peer):
    header = bytearray()
    while not header.endswith(b'\r\n\r\n'):
        part = peer.recv(1)
        if not part or len(header) > 8192:
            raise SetupError('ticket reply ended before complete headers')
        header.extend(part)
    lines = bytes(header).split(b'\r\n')
    if not lines[0].startswith(b'HTTP/1.1 200 '):
        raise SetupError(f'/tickets returned {lines[0]!r}')
    lengths = [line.split(b':', 1)[1].strip() for line in lines[1:]
               if line.lower().startswith(b'content-length:')]
    if len(lengths) != 1 or not lengths[0].isdigit():
        raise SetupError('ticket reply has no single numeric Content-Length')
    return int(lengths[0])


def read_exact(peer, size):
    data = bytearray()
    while len(data) < size:
        block = peer.recv(min(65536, size - len(data)))
        if not block:
            raise SetupError('ticket reply ended before the first 64 KiB')
        data.extend(block)
    return data


def read_to_eof(peer, body):
    while block := peer.recv(262144):
        body.extend(block)
    return bytes(body)


def padding(root, signer, secret, first_number):
    lines = sign_rows(root, signer, secret, 'padding',
                      [(first_number, 'seat-padding'),
                       (first_number, 'seat-paddingx')]).splitlines(keepends=True)
    short, long = lines
    if len(long) != len(short) + 1:
        raise SetupError('signed padding lines do not differ by one byte')
    copies, long_copies = divmod(MIB, len(short))
    if long_copies > copies:
        raise SetupError('cannot construct exactly 1 MiB of signed lines')
    result = short * (copies - long_copies) + long * long_copies
    if len(result) != MIB or not result.endswith(b'\n'):
        raise SetupError('signed growth is not exactly 1 MiB')
    return result


def wait_count(before_200, before_incomplete):
    deadline = time.monotonic() + 2
    while time.monotonic() < deadline:
        body = metrics()
        counted_200 = metric(body, COUNT_200) - before_200
        incomplete = metric(body, COUNT_INCOMPLETE) - before_incomplete
        if counted_200 + incomplete >= 1:
            return counted_200, incomplete
        time.sleep(.05)
    raise SetupError('ticket reply was not counted after EOF')


def run_case(root, hub_binary, keyring, original, maximum, name, added):
    source = root / f'{name}-start.txt'
    source.write_bytes(original)
    with running_hub(root, hub_binary, source, keyring) as (hub, _):
        before = metrics()
        before_200 = metric(before, COUNT_200)
        before_incomplete = metric(before, COUNT_INCOMPLETE)
        with socket.socket() as peer:
            peer.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 16 * 1024)
            peer.settimeout(9)
            peer.connect(STATUS)
            peer.sendall(REQUEST)
            length = read_headers(peer)
            if length != len(original):
                raise SetupError(f'{name} Content-Length {length} differs from loaded list')
            body = read_exact(peer, 64 * 1024)
            rcvbuf = peer.getsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF)
            bound = len(body) + rcvbuf + maximum + 8192 + 8192
            if bound >= len(original) // 2:
                raise SetupError('list is too small to bound the hub read before mutation')
            wait_blocked(peer.getsockname()[1])
            if hub.poll() is not None:
                raise SetupError('hub exited while its ticket send was blocked')
            if name == 'grown':
                with source.open('ab') as output:
                    output.write(added)
                    output.flush()
            else:
                half = original.rfind(b'\n', 0, len(original) // 2) + 1
                if half <= 0 or half >= len(original) // 2 + 1:
                    raise SetupError('could not find a line boundary near half the list')
                with source.open('r+b') as output:
                    output.truncate(half)
                    output.flush()
            peer.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, MIB)
            received = read_to_eof(peer, body)
        counted_200, incomplete = wait_count(before_200, before_incomplete)
        if hub.poll() is not None:
            raise SetupError('hub exited during ticket download')
        return received, length, counted_200, incomplete


def main(hub_binary, signer):
    maximum = wmem_max()
    target = 4 * (maximum + MIB)
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        secret, keyring = keys(root, signer)
        sample = sign_range(root, signer, secret, 'sample', 0, 100)
        shortest = min(map(len, sample.splitlines(keepends=True)))
        count = target // shortest + 1
        original = sign_range(root, signer, secret, 'large', 0, count)
        if len(original) < target:
            raise SetupError('signed start list did not reach the required size')
        added = padding(root, signer, secret, count)

        grown, size, grown_200, grown_incomplete = run_case(
            root, hub_binary, keyring, original, maximum, 'grown', added)
        grown_ok = grown == original and grown_200 == 1 and grown_incomplete == 0
        if grown_ok:
            print('result: ok grown file: sent the loaded list', flush=True)
        elif grown == original:
            print(f'result: grown file: sent the loaded list but counted 200={grown_200}, '
                  f'incomplete={grown_incomplete}', flush=True)
        elif grown == original + added:
            print(f'result: grown file: sent 1048576 bytes beyond Content-Length {size}',
                  flush=True)
        else:
            print(f'result: grown file: sent {len(grown)} of {size} body bytes '
                  f'(counted 200={grown_200}, incomplete={grown_incomplete})', flush=True)

        shrunk, size, shrunk_200, shrunk_incomplete = run_case(
            root, hub_binary, keyring, original, maximum, 'shrunk', added)
        shrunk_ok = shrunk == original and shrunk_200 == 1 and shrunk_incomplete == 0
        if shrunk_ok:
            print('result: ok shrunk file: sent the loaded list', flush=True)
        elif len(shrunk) < size and shrunk_200 == 1 and shrunk_incomplete == 0:
            print(f'result: shrunk file: sent {len(shrunk)} of {size} body bytes '
                  'and counted the reply as 200', flush=True)
        elif len(shrunk) < size and shrunk_200 == 0 and shrunk_incomplete == 1:
            print(f'result: shrunk file: sent {len(shrunk)} of {size} body bytes '
                  '(counted incomplete)', flush=True)
        else:
            print(f'result: shrunk file: sent {len(shrunk)} of {size} body bytes '
                  f'(counted 200={shrunk_200}, incomplete={shrunk_incomplete})', flush=True)
        return 0 if grown_ok and shrunk_ok else 1


if __name__ == '__main__':
    try:
        if len(sys.argv) != 3:
            raise SetupError('usage: test_hub_tickets_send_change.py '
                             '<gate-hub-test> <ticket_sign>')
        sys.exit(main(sys.argv[1], sys.argv[2]))
    except (SetupError, OSError, subprocess.SubprocessError, ValueError) as exc:
        print(f'setup error: {exc}', flush=True)
        sys.exit(2)
