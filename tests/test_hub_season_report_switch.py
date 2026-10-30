#!/usr/bin/env python3
"""A report recorded during a season switch must keep its ticket used."""

from pathlib import Path
import socket
import struct
import subprocess
import sys
import tempfile
import time

from hub_ticket_support import (SetupError, free_port, http_get, keys,
                                require_free, running_hub, scan, sign_range)

SOURCE = Path(__file__).resolve().parents[1]
STUB = SOURCE / 'lab' / 'stub.py'


def start_stub(root, signer, secret):
    certs = root / 'certs'
    subprocess.run(['sh', str(SOURCE / 'lab' / 'device-certs.sh'), str(certs)],
                   check=True, capture_output=True, timeout=30)
    data = root / 'tickets.gpb'
    data.write_bytes(b'GPST0001' + bytes(64))
    tls_port = free_port()
    while tls_port == 8080:
        tls_port = free_port()
    log = root / 'stub.log'
    output = log.open('wb')
    try:
        process = subprocess.Popen(
            [sys.executable, str(STUB), '--data', str(data), '--plain-port', '8080',
             '--tls-port', str(tls_port), '--credentials-dir', str(certs / 'dc'),
             '--season-key', str(secret), '--season-count', '2000',
             '--season-signer', signer], stdout=subprocess.DEVNULL, stderr=output)
    finally:
        output.close()
    try:
        deadline = time.monotonic() + 15
        while time.monotonic() < deadline:
            if process.poll() is not None:
                raise SetupError(f'stub exited during startup: {log.read_text(errors="replace")[-500:]}')
            try:
                status, _, body = http_get(8080, '/season.txt', timeout=1)
                if status == 200:
                    return process, body
                raise SetupError(f'stub /season.txt returned HTTP {status}')
            except (OSError, socket.timeout):
                time.sleep(.05)
        raise SetupError('stub did not serve /season.txt on port 8080')
    except BaseException:
        process.terminate()
        process.wait(timeout=5)
        raise


def wait_season_state(log, hub, stub, state, timeout):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if hub.poll() is not None or stub.poll() is not None:
            raise SetupError(f'hub or stub exited while waiting for season {state}')
        if f'event=season_list state={state}' in log.read_text(errors='replace'):
            return
        time.sleep(.05)
    raise SetupError(f'no season {state} within {timeout} s')


def record_report(port, barcode):
    payload = b'a' * 32 + b' gate1 ' + barcode.rstrip(b'\n')
    with socket.create_connection(('127.0.0.1', port), timeout=3) as peer:
        peer.sendall(b'GTP1' + struct.pack('!BBHII', 2, 9, 0, len(payload), 1) + payload)

        def exact(size):
            data = b''
            while len(data) < size:
                chunk = peer.recv(size - len(data))
                if not chunk:
                    raise SetupError('truncated report reply')
                data += chunk
            return data

        head = exact(16)
        if (head[:4] != b'GTP1' or head[4] != 2 or head[5] != 10 or
                struct.unpack('!I', head[8:12])[0] != len(b'RECORDED') or
                exact(len(b'RECORDED')) != b'RECORDED'):
            raise SetupError('offline report was not RECORDED')


def main(hub_binary, signer):
    require_free(8080)
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        secret, keyring = keys(root, signer)
        initial = sign_range(root, signer, secret, 'initial', 0, 100)
        source = root / 'hub-start.txt'
        source.write_bytes(initial)
        lines = initial.splitlines(keepends=True)
        extra = sign_range(root, signer, secret, 'extra', 150, 152).splitlines()
        ticket_x, ticket_z = extra
        release = root / 'release'
        log = root / f'hub-{source.stem}.log'
        with running_hub(root, hub_binary, source, keyring, GATEPOST_SYNC='1',
                         GATEPOST_DC_HOST='127.0.0.1',
                         GATEPOST_TEST_SEASON_HOLD=str(release)) as (hub, port):
            if scan(port, ticket_x) != 'REJECT':
                raise SetupError('initial X rejection failed')
            stub, season = start_stub(root, signer, secret)
            try:
                season_lines = season.splitlines(keepends=True)
                if len(season_lines) != 2000 or season_lines[:100] != lines:
                    raise SetupError('stub season list does not begin with the hub start list')
                if [line.rstrip(b'\n') for line in season_lines[150:152]] != extra:
                    raise SetupError('stub season list does not hold X and Z as lines 150 and 151')
                wait_season_state(log, hub, stub, 'test_hold', 40)
                record_report(port, ticket_x)
                if 'event=season_list state=installed' in log.read_text(errors='replace'):
                    raise SetupError('season hold expired before the report completed')
                release.touch()
                wait_season_state(log, hub, stub, 'installed', 15)
                if scan(port, ticket_z) != 'ACCEPT':
                    raise SetupError('season-only ticket Z was not accepted after the switch')
                if scan(port, ticket_x) == 'REJECT':
                    print('result: ok report recorded during the switch kept', flush=True)
                    return 0
                print('result: report recorded during the switch lost', flush=True)
                return 1
            finally:
                if stub.poll() is None:
                    stub.terminate()
                stub.wait(timeout=5)


if __name__ == '__main__':
    try:
        if len(sys.argv) != 3:
            raise SetupError('usage: test_hub_season_report_switch.py <gate-hub-test> <ticket_sign>')
        sys.exit(main(sys.argv[1], sys.argv[2]))
    except (SetupError, OSError, subprocess.SubprocessError, ValueError) as exc:
        print(f'setup error: {exc}', flush=True)
        sys.exit(2)
