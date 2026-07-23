#!/usr/bin/env python3
"""Exercise STARTTLS, stable Message-ID on uncertain submission, and durable sent state."""
import os
import re
import socket
import ssl
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

binary = sys.argv[1]


def line(stream):
    value = stream.readline()
    if not value:
        raise EOFError
    return value


with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    cert, key = root / 'cert.pem', root / 'key.pem'
    subprocess.run(['openssl', 'req', '-x509', '-nodes', '-newkey', 'rsa:2048',
                    '-days', '1', '-subj', '/CN=localhost',
                    '-addext', 'subjectAltName=DNS:localhost',
                    '-keyout', str(key), '-out', str(cert)], check=True,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain(str(cert), str(key))
    listener = socket.socket()
    listener.bind(('127.0.0.1', 0))
    listener.listen(4)
    listener.settimeout(.2)
    smtp_port = listener.getsockname()[1]
    messages = []
    stop = threading.Event()

    def serve_smtp():
        while not stop.is_set():
            try:
                connection, _ = listener.accept()
            except socket.timeout:
                continue
            except OSError:
                break
            try:
                connection.settimeout(5)
                stream = connection.makefile('rwb', buffering=0)
                stream.write(b'220 localhost test smtp\r\n')
                encrypted = False
                while True:
                    command = line(stream)
                    if command.startswith(b'EHLO'):
                        if encrypted:
                            stream.write(b'250-localhost\r\n250 SIZE 100000\r\n')
                        else:
                            stream.write(b'250-localhost\r\n250-STARTTLS\r\n250 SIZE 100000\r\n')
                    elif command.startswith(b'STARTTLS'):
                        stream.write(b'220 Go ahead\r\n')
                        stream.close()
                        connection = context.wrap_socket(connection, server_side=True)
                        stream = connection.makefile('rwb', buffering=0)
                        encrypted = True
                    elif command.startswith((b'MAIL FROM:', b'RCPT TO:')):
                        assert encrypted
                        stream.write(b'250 OK\r\n')
                    elif command.startswith(b'DATA'):
                        stream.write(b'354 Send data\r\n')
                        data = bytearray()
                        while True:
                            chunk = line(stream)
                            if chunk == b'.\r\n':
                                break
                            data.extend(chunk)
                        messages.append(bytes(data))
                        if len(messages) == 1:
                            break  # Message accepted, final reply lost.
                        stream.write(b'250 queued\r\n')
                    elif command.startswith(b'QUIT'):
                        stream.write(b'221 bye\r\n')
                        break
                    else:
                        raise AssertionError(command)
            except (EOFError, OSError):
                pass
            finally:
                stream.close()
                connection.close()

    thread = threading.Thread(target=serve_smtp, daemon=True)
    thread.start()
    state = root / 'alerts.state'
    config = root / 'hub.conf'
    config.write_text(f'smtp_url=smtp://localhost:{smtp_port}\n'
                      f'smtp_ca={cert}\n'
                      'smtp_from=alerts@elsworne.example\n'
                      'smtp_to=manager@elsworne.example\n'
                      f'state_file={state}\nalert_after_seconds=1\n')
    tickets = root / 'tickets.txt'
    tickets.write_text('GP-000000000000\n')
    with socket.socket() as reserved:
        reserved.bind(('127.0.0.1', 0))
        hub_port = reserved.getsockname()[1]
    env = dict(os.environ, GATEPOST_ALERTS='1', GATEPOST_HUB_CONFIG=str(config))

    hub_log = open(root / 'hub.log', 'wb')

    def start_hub():
        process = subprocess.Popen([binary, str(tickets), str(hub_port), 'pool'],
                                   env=env, stdout=subprocess.PIPE, stderr=hub_log)
        assert process.stdout.readline().startswith(b'listening=')
        return process

    process = start_hub()
    try:
        with socket.create_connection(('127.0.0.1', hub_port), timeout=2) as connection:
            connection.sendall(b'STATS gateA\n')
            assert connection.recv(64).startswith(b'scans=')
        deadline = time.monotonic() + 18
        while len(messages) < 2 and time.monotonic() < deadline:
            time.sleep(.1)
        assert len(messages) == 2, (messages, state.read_text() if state.exists() else "no state", (root / "hub.log").read_text())
        ids = [re.search(rb'^Message-ID: (.+)\r?$', item, re.M).group(1)
               for item in messages]
        assert ids[0] == ids[1], ids
        assert b'Subject: Gate gateA offline' in messages[0]
        deadline = time.monotonic() + 3
        while ('gateA ' not in state.read_text() or not state.read_text().strip().endswith(' 1')) and time.monotonic() < deadline:
            time.sleep(.1)
        assert state.read_text().strip().endswith(' 1')
        deadline = time.monotonic() + 5
        while 'event=mail_alert gate=gateA state=sent' not in (root / 'hub.log').read_text() and time.monotonic() < deadline:
            time.sleep(.1)
        assert 'event=mail_alert gate=gateA state=sent' in (root / 'hub.log').read_text(), (state.read_text() if state.exists() else "no state", (root / "hub.log").read_text())
        process.terminate()
        process.wait(timeout=3)
        process = start_hub()
        time.sleep(2)
        assert len(messages) == 2
        hub_log.flush()
        lines = (root / 'hub.log').read_text().splitlines()
        assert sum('event=mail_alert gate=gateA state=failed' in item for item in lines) == 1
        assert sum('event=mail_alert gate=gateA state=sent' in item for item in lines) == 1
        assert all('alert SMTP:' not in item and 'alert sent gate=' not in item for item in lines)
    finally:
        process.terminate()
        process.wait(timeout=3)
        stop.set()
        listener.close()
        thread.join(timeout=2)
        hub_log.close()
