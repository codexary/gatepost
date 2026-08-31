#!/usr/bin/env python3
"""The hub syncs the directory after it renames a new alert state into place."""
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import time

from strace_calls import calls, stop_traced

with tempfile.TemporaryDirectory() as temporary:
    root = Path(temporary)
    state = root / 'alerts.state'
    config = root / 'hub.conf'
    # No alert falls due within the test, so the mail settings are never used.
    config.write_text('smtp_url=smtp://127.0.0.1:9\n'
                      f'smtp_ca={root / "ca.pem"}\n'
                      'smtp_from=alerts@elsworne.example\n'
                      'smtp_to=manager@elsworne.example\n'
                      f'state_file={state}\nalert_after_seconds=3600\n')
    tickets = root / 'tickets.txt'
    tickets.write_text('GP-000000000001\n')
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0))
        port = sock.getsockname()[1]
    trace = root / 'trace.txt'
    env = dict(os.environ, GATEPOST_ALERTS='1', GATEPOST_HUB_CONFIG=str(config),
               ASAN_OPTIONS='detect_leaks=0')
    hub = subprocess.Popen(['strace', '-f', '-y', '-e', 'trace=/^(fsync|rename.*)$', '-o',
                            str(trace), sys.argv[1], str(tickets), str(port), 'pool'],
                           env=env, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    try:
        assert hub.stdout.readline().startswith(b'listening=')
        with socket.create_connection(('127.0.0.1', port), timeout=2) as peer:
            peer.sendall(b'STATS gateA\n')
            assert peer.recv(64).startswith(b'scans=')
        deadline = time.monotonic() + 3
        while not (state.exists() and 'gateA ' in state.read_text()):
            assert time.monotonic() < deadline, 'alert state was not written'
            time.sleep(.05)
    finally:
        stop_traced(hub)
    traced = calls(trace)
    renamed = [index for index, call in enumerate(traced) if call.startswith('rename')
               and f'"{state}"' in call and call.endswith('= 0')]
    synced = [index for index, call in enumerate(traced) if call.startswith('fsync(')
              and f'<{root}>' in call and call.endswith('= 0')]
    assert renamed, traced
    for position, index in enumerate(renamed):
        following = renamed[position + 1] if position + 1 < len(renamed) else len(traced)
        assert any(index < sync < following for sync in synced), traced
