#!/usr/bin/env python3
"""Record a hub listener restart after an actively closed connection, then show on a plain
listener why the hub sets SO_REUSEADDR: without it the same restart fails while TIME_WAIT lasts.
The connection left in TIME_WAIT keeps the setting of the listener that accepted it, so each
run sets the option the same way on the old listener and on the new one."""
from pathlib import Path
import errno
import os
import socket
import subprocess
import time

with socket.socket() as reserved:
    reserved.bind(('127.0.0.1', 0))
    port = reserved.getsockname()[1]

def start():
    # The drill is about SO_REUSEADDR and sends a plaintext line, so the second hub
    # leaves out the container's device TLS settings.
    env = {key: value for key, value in os.environ.items()
           if not key.startswith('GATEPOST_TLS_')}
    process = subprocess.Popen(['/src/build/debug/gate-hub-test', '/tickets/tickets.txt',
                                str(port), 'pool'], stdout=subprocess.PIPE,
                               stderr=subprocess.PIPE, env=env)
    line = process.stdout.readline().decode().strip()
    print(line, flush=True)
    assert line.startswith('listening='), line
    return process

hub = start()
with socket.create_connection(('127.0.0.1', port), timeout=3) as client:
    client.sendall(b'BAD\n')
    client.recv(128)
time.sleep(.1)
state = subprocess.run(['ss', '-tan', 'state', 'time-wait'], capture_output=True,
                       text=True, check=True).stdout
print('TIME_WAIT for listener:', any(f':{port}' in row for row in state.splitlines()),
      flush=True)
hub.terminate()
hub.communicate(timeout=3)
hub = start()
hub.terminate()
hub.communicate(timeout=3)
print('immediate restart: success', flush=True)


def plain_listener(number, reuse):
    listener = socket.socket()
    if reuse:
        listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    listener.bind(('127.0.0.1', number))
    listener.listen()
    return listener

def plain_restart(reuse):
    with socket.socket() as reserved:
        reserved.bind(('127.0.0.1', 0))
        number = reserved.getsockname()[1]
    listener = plain_listener(number, reuse)
    client = socket.create_connection(('127.0.0.1', number))
    served, _ = listener.accept()
    served.close()  # the server side closes first, so its end of the connection enters TIME_WAIT
    client.close()
    listener.close()
    time.sleep(.1)
    try:
        plain_listener(number, reuse).close()
        return 'success'
    except OSError as failure:
        return errno.errorcode.get(failure.errno, str(failure.errno))

for reuse in (False, True):
    print(f'plain listener restart reuse={int(reuse)}: {plain_restart(reuse)}', flush=True)
