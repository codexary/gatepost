#!/usr/bin/env python3
"""Keep one HTTP connection open until the drill asks for its second request."""
import argparse
import errno
import hashlib
from pathlib import Path
import re
import socket
import time


def exchange(connection, request):
    deadline = time.monotonic() + 3
    connection.settimeout(3)
    connection.sendall(request)
    header = bytearray()
    while not header.endswith(b'\r\n\r\n'):
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            raise TimeoutError
        connection.settimeout(remaining)
        data = connection.recv(1)
        if not data:
            return 'closed'
        header.extend(data)
        if len(header) > 8192:
            raise ValueError('response header too large')
    status = bytes(header).split(b'\r\n', 1)[0].decode('ascii')
    if not re.fullmatch(r'HTTP/1\.[01] [0-9]{3} [\x20-\x7e]*', status):
        raise ValueError('invalid status line')
    return 'reply ' + status


def outcome(connection, request):
    try:
        return exchange(connection, request)
    except ConnectionResetError:
        return 'reset'
    except TimeoutError:
        return 'timeout'
    except OSError as error:
        if error.errno == errno.ECONNRESET:
            return 'reset'
        return 'error ' + type(error).__name__
    except Exception as error:
        return 'error ' + type(error).__name__


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('mode', choices=('keep', 'fresh'))
    parser.add_argument('--signal', type=Path)
    args = parser.parse_args()
    if args.mode == 'keep' and args.signal is None:
        parser.error('keep mode requires --signal')
    etag = '"' + hashlib.sha256(Path('/src/lab/data/tickets.gpb').read_bytes()).hexdigest() + '"'
    request = ('GET /tickets.gpb HTTP/1.1\r\nHost: api.elsworne.example\r\n'
               f'If-None-Match: {etag}\r\nConnection: keep-alive\r\n\r\n').encode('ascii')
    with socket.create_connection(('10.77.30.10', 8080), 3) as connection:
        first = outcome(connection, request)
        if args.mode == 'fresh':
            print(first.removeprefix('reply '), flush=True)
            return 0 if first.startswith('reply HTTP/1.1 304 ') else 1
        print('first ' + first, flush=True)
        if not first.startswith('reply HTTP/1.1 304 '):
            return 1
        print('port ' + str(connection.getsockname()[1]), flush=True)
        deadline = time.monotonic() + 90
        while not args.signal.exists():
            if time.monotonic() >= deadline:
                print('timeout', flush=True)
                return 1
            time.sleep(0.05)
        # Reuse this socket; never reconnect or retry on another connection.
        print(outcome(connection, request), flush=True)
    return 0


if __name__ == '__main__':
    try:
        raise SystemExit(main())
    except Exception as error:
        print('error ' + type(error).__name__, flush=True)
        raise SystemExit(1)
