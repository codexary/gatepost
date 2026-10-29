#!/usr/bin/env python3
"""Check data-centre and watcher mail, recovery, and saved incidents."""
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

BINARY = sys.argv[1]
FROM = b'From: <alerts@elsworne.example>'
TO = b'To: <manager@elsworne.example>'


def wait_for(predicate, timeout=15):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if predicate():
            return
        time.sleep(.1)
    assert predicate(), 'timed out waiting for condition'


class Smtp:
    def __init__(self, cert, key):
        self.context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        self.context.load_cert_chain(str(cert), str(key))
        self.listener = socket.socket()
        self.listener.bind(('127.0.0.1', 0))
        self.listener.listen(4)
        self.listener.settimeout(.2)
        self.messages = []
        self.stop = threading.Event()
        self.thread = threading.Thread(target=self.serve, daemon=True)
        self.thread.start()

    def serve(self):
        while not self.stop.is_set():
            try:
                connection, _ = self.listener.accept()
            except socket.timeout:
                continue
            except OSError:
                break
            stream = None
            try:
                connection.settimeout(5)
                stream = connection.makefile('rwb', buffering=0)
                stream.write(b'220 localhost test smtp\r\n')
                encrypted = False
                while True:
                    command = stream.readline()
                    if not command:
                        break
                    if command.startswith(b'EHLO'):
                        stream.write(b'250-localhost\r\n250 SIZE 100000\r\n' if encrypted else
                                     b'250-localhost\r\n250-STARTTLS\r\n250 SIZE 100000\r\n')
                    elif command.startswith(b'STARTTLS'):
                        stream.write(b'220 Go ahead\r\n')
                        stream.close()
                        connection = self.context.wrap_socket(connection, server_side=True)
                        stream = connection.makefile('rwb', buffering=0)
                        encrypted = True
                    elif command.startswith((b'MAIL FROM:', b'RCPT TO:')):
                        assert encrypted
                        stream.write(b'250 OK\r\n')
                    elif command.startswith(b'DATA'):
                        stream.write(b'354 Send data\r\n')
                        data = bytearray()
                        while True:
                            chunk = stream.readline()
                            if chunk == b'.\r\n':
                                break
                            data.extend(chunk)
                        self.messages.append(bytes(data))
                        stream.write(b'250 queued\r\n')
                    elif command.startswith(b'QUIT'):
                        stream.write(b'221 bye\r\n')
                        break
                    else:
                        raise AssertionError(command)
            except (EOFError, OSError):
                pass
            finally:
                if stream:
                    stream.close()
                connection.close()

    def count(self, subject):
        return sum(b'Subject: ' + subject.encode() in message for message in self.messages)

    def check(self, subject, expected):
        selected = [message for message in self.messages
                    if b'Subject: ' + subject.encode() in message]
        assert len(selected) == expected, (subject, expected, self.messages)
        assert all(FROM in message and TO in message for message in selected)
        ids = [re.search(rb'^Message-ID: ([^\r\n]+)\r?$', message, re.M).group(1)
               for message in selected]
        assert len(ids) == len(set(ids)), ids
        prefix = b'data-centre' if subject == 'Data centre unreachable' else b'uplink-watcher'
        assert all(re.fullmatch(rb'<' + prefix + rb'-[0-9]+@hub\.venue\.lan>', item)
                   for item in ids), ids

    def close(self):
        self.stop.set()
        self.listener.close()
        self.thread.join(timeout=2)


class DcListener:
    def __init__(self):
        self.listener = socket.socket()
        self.listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.listener.bind(('127.0.0.1', 8080))
        self.listener.listen(8)
        self.listener.settimeout(.2)
        self.stop = threading.Event()
        self.thread = threading.Thread(target=self.serve, daemon=True)
        self.thread.start()

    def serve(self):
        while not self.stop.is_set():
            try:
                connection, _ = self.listener.accept()
                connection.close()
            except socket.timeout:
                continue
            except OSError:
                break

    def close(self):
        self.stop.set()
        self.listener.close()
        self.thread.join(timeout=2)


with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    cert, key = root / 'cert.pem', root / 'key.pem'
    subprocess.run(['openssl', 'req', '-x509', '-nodes', '-newkey', 'rsa:2048',
                    '-days', '1', '-subj', '/CN=localhost',
                    '-addext', 'subjectAltName=DNS:localhost',
                    '-keyout', str(key), '-out', str(cert)], check=True,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    smtp = Smtp(cert, key)
    state, config = root / 'alerts.state', root / 'hub.conf'
    heartbeat = root / 'uplink.heartbeat'
    tickets = root / 'tickets.txt'
    tickets.write_text('GP-000000000000\n')
    with socket.socket() as reserved:
        reserved.bind(('127.0.0.1', 0))
        hub_port = reserved.getsockname()[1]
    log = root / 'hub.log'
    log_file = log.open('wb')
    env = dict(os.environ, GATEPOST_ALERTS='1', GATEPOST_DC_PROBE='1',
               GATEPOST_DC_HOST='127.0.0.1', GATEPOST_HUB_CONFIG=str(config))
    process = None
    dc = None
    beat_stop = threading.Event()
    beat_thread = None

    def configure(watcher):
        config.write_text(f'smtp_url=smtp://localhost:{smtp.listener.getsockname()[1]}\n'
                          f'smtp_ca={cert}\n'
                          'smtp_from=alerts@elsworne.example\n'
                          'smtp_to=manager@elsworne.example\n'
                          f'state_file={state}\nalert_after_seconds=5\n' +
                          (f'uplink_heartbeat_file={heartbeat}\n' if watcher else ''))

    def start_hub():
        process = subprocess.Popen([BINARY, str(tickets), str(hub_port), 'pool'],
                                   env=env, stdout=subprocess.PIPE, stderr=log_file)
        assert process.stdout.readline().startswith(b'listening=')
        process.stdout.close()
        return process

    def stop_hub():
        global process
        process.terminate()
        process.wait(timeout=4)

    def logs_contain(text):
        return text in log.read_text()

    def beats():
        while not beat_stop.is_set():
            heartbeat.touch()
            beat_stop.wait(.5)

    def start_beats():
        global beat_thread
        beat_stop.clear()
        beat_thread = threading.Thread(target=beats, daemon=True)
        beat_thread.start()

    def stop_beats():
        beat_stop.set()
        beat_thread.join(timeout=2)

    try:
        configure(True)
        dc = DcListener()
        start_beats()
        process = start_hub()
        wait_for(lambda: logs_contain('event=dc_link state=connected'), 10)
        time.sleep(6)
        smtp.check('Uplink watcher stopped', 0)

        # A failed probe round followed by recovery before five seconds is transient.
        dc.close()
        dc = None
        wait_for(lambda: logs_contain('event=dc_link state=failed'), 8)
        dc = DcListener()
        wait_for(lambda: log.read_text().count('event=dc_link state=connected') >= 2, 8)
        smtp.check('Data centre unreachable', 0)

        dc.close()
        dc = None
        wait_for(lambda: smtp.count('Data centre unreachable') == 1, 12)
        wait_for(lambda: log.read_text().count('event=mail_alert alert=data_centre state=sent') == 1, 10)
        time.sleep(11)
        smtp.check('Data centre unreachable', 1)
        dc = DcListener()
        wait_for(lambda: log.read_text().count('event=dc_link state=connected') >= 3, 8)
        dc.close()
        dc = None
        wait_for(lambda: smtp.count('Data centre unreachable') == 2, 12)
        wait_for(lambda: log.read_text().count('event=mail_alert alert=data_centre state=sent') == 2, 10)
        smtp.check('Data centre unreachable', 2)
        dc = DcListener()
        wait_for(lambda: log.read_text().count('event=dc_link state=connected') >= 4, 8)

        stop_beats()
        wait_for(lambda: smtp.count('Uplink watcher stopped') == 1, 10)
        wait_for(lambda: log.read_text().count('event=mail_alert alert=uplink_watcher state=sent') == 1, 10)
        time.sleep(11)
        smtp.check('Uplink watcher stopped', 1)
        start_beats()
        wait_for(lambda: ':uplink-watcher 0 0 0' in state.read_text(), 4)
        stop_beats()
        wait_for(lambda: smtp.count('Uplink watcher stopped') == 2, 10)
        wait_for(lambda: log.read_text().count('event=mail_alert alert=uplink_watcher state=sent') == 2, 10)
        smtp.check('Uplink watcher stopped', 2)

        stop_hub()
        configure(False)
        heartbeat.unlink(missing_ok=True)
        process = start_hub()
        time.sleep(7)
        smtp.check('Uplink watcher stopped', 2)

        stop_hub()
        configure(True)
        start_beats()
        process = start_hub()
        wait_for(lambda: ':uplink-watcher 0 0 0' in state.read_text(), 5)
        dc.close()
        dc = None
        wait_for(lambda: smtp.count('Data centre unreachable') == 3, 12)
        wait_for(lambda: log.read_text().count('event=mail_alert alert=data_centre state=sent') == 3, 10)
        stop_hub()
        process = start_hub()
        time.sleep(11)
        smtp.check('Data centre unreachable', 3)
        stop_beats()
        stop_hub()
        heartbeat.unlink(missing_ok=True)
        process = start_hub()
        time.sleep(2)
        smtp.check('Uplink watcher stopped', 2)
        wait_for(lambda: smtp.count('Uplink watcher stopped') == 3, 10)
        wait_for(lambda: log.read_text().count('event=mail_alert alert=uplink_watcher state=sent') == 3, 10)
        smtp.check('Uplink watcher stopped', 3)
        smtp.check('Data centre unreachable', 3)
        wait_for(lambda: log.read_text().count('event=mail_alert alert=data_centre state=sent') == 3)
        wait_for(lambda: log.read_text().count('event=mail_alert alert=uplink_watcher state=sent') == 3)
    finally:
        if process and process.poll() is None:
            process.terminate()
            process.wait(timeout=4)
        if beat_thread and beat_thread.is_alive():
            stop_beats()
        if dc:
            dc.close()
        smtp.close()
        log_file.close()
