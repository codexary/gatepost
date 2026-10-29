#!/usr/bin/env python3
"""A successful sync must install the signed season list for hub decisions."""

from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import time

from hub_ticket_support import (SetupError, free_port, http_get, keys, metric, metrics,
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


def main(hub_binary, signer):
    require_free(8080)
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        secret, keyring = keys(root, signer)
        initial = sign_range(root, signer, secret, 'initial', 0, 100)
        source = root / 'hub-start.txt'
        source.write_bytes(initial)
        lines = initial.splitlines(keepends=True)
        extra = sign_range(root, signer, secret, 'extra', 150, 151).splitlines()[0]
        with running_hub(root, hub_binary, source, keyring, GATEPOST_SYNC='1',
                         GATEPOST_DC_HOST='127.0.0.1') as (hub, port):
            if scan(port, lines[10]) != 'ACCEPT' or scan(port, extra) != 'REJECT':
                raise SetupError('initial Y acceptance or X rejection failed')
            stub, season = start_stub(root, signer, secret)
            try:
                season_lines = season.splitlines(keepends=True)
                if len(season_lines) != 2000 or season_lines[:100] != lines:
                    raise SetupError('stub season list does not begin with the hub start list')
                if season_lines[150].rstrip(b'\n') != extra:
                    raise SetupError('stub season list does not hold ticket X as line 150')
                success_deadline = time.monotonic() + 40
                successes = 0
                while time.monotonic() < success_deadline:
                    if hub.poll() is not None or stub.poll() is not None:
                        raise SetupError('hub or stub exited while waiting for sync')
                    successes = metric(metrics(),
                                       'gatepost_dc_sync_attempts_total{outcome="success"}')
                    if successes >= 1:
                        break
                    time.sleep(.1)
                else:
                    raise SetupError('no successful data-centre sync within 40 s')

                accepted = False
                reload_deadline = time.monotonic() + 10
                while time.monotonic() < reload_deadline:
                    if hub.poll() is not None:
                        raise SetupError('hub exited while waiting for season reload')
                    if scan(port, extra) == 'ACCEPT':
                        accepted = True
                        break
                    time.sleep(.5)
                if not accepted:
                    successes = metric(metrics(),
                                       'gatepost_dc_sync_attempts_total{outcome="success"}')
                    print('result: season-only ticket still rejected 10 s after a successful '
                          f'sync (successes={successes})', flush=True)
                    return 1
                print('result: ok season ticket reloaded', flush=True)

                used = scan(port, extra) == 'REJECT'
                print('result: ok season ticket used once' if used else
                      'result: season ticket accepted twice after the reload', flush=True)
                carried = scan(port, lines[10]) == 'REJECT'
                print('result: ok used mark carried' if carried else
                      'result: used mark lost in the reload', flush=True)
                status, _, served = http_get(8081, '/tickets')
                if status != 200:
                    raise SetupError(f'/tickets returned HTTP {status}')
                same = served == season
                print('result: ok /tickets serves the season list' if same else
                      'result: /tickets does not serve the reloaded season list', flush=True)
                return 0 if used and carried and same else 1
            finally:
                if stub.poll() is None:
                    stub.terminate()
                stub.wait(timeout=5)


if __name__ == '__main__':
    try:
        if len(sys.argv) != 3:
            raise SetupError('usage: test_hub_season_reload.py <gate-hub-test> <ticket_sign>')
        sys.exit(main(sys.argv[1], sys.argv[2]))
    except (SetupError, OSError, subprocess.SubprocessError, ValueError) as exc:
        print(f'setup error: {exc}', flush=True)
        sys.exit(2)
