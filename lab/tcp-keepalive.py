#!/usr/bin/env python3
"""How long does TCP keepalive take to notice a peer that vanished from an idle connection?

The hub's own listeners do not use keepalive; this drill uses a listener of its own on the hub
(port 7900) so the kernel's behaviour can be watched without the hub's deadlines in the way.
It prints the kernel defaults, then sets TCP_KEEPIDLE=2, TCP_KEEPINTVL=1 and TCP_KEEPCNT=3 on the
accepted socket, cuts gate1's side with iptables and samples `ss -tio` on the hub every half second.
"""
from datetime import datetime, timezone
import select
import shlex
import subprocess
import time

COMPOSE = ['docker', 'compose', '-f', 'lab/compose.yaml']
def run(*args, check=True):
    command = COMPOSE + list(args)
    print('$ ' + shlex.join(command), flush=True)
    return subprocess.run(command, capture_output=True, text=True, check=check)
def stamp():
    return datetime.now(timezone.utc).isoformat(timespec='milliseconds')

print('machine=' + run('exec', '-T', 'hub', 'uname', '-m').stdout.strip())
print('kernel=' + run('exec', '-T', 'hub', 'uname', '-r').stdout.strip())
defaults = run('exec', '-T', 'hub', 'sh', '-c', 'cd /proc/sys/net/ipv4 && '
               'echo time=$(cat tcp_keepalive_time) intvl=$(cat tcp_keepalive_intvl) '
               'probes=$(cat tcp_keepalive_probes)').stdout.strip()
print('kernel defaults ' + defaults)
print('this drill sets TCP_KEEPIDLE=2 TCP_KEEPINTVL=1 TCP_KEEPCNT=3 on its own socket')
server_command = COMPOSE + ['exec', '-T', 'hub', 'python3', '-u', '-c',
    "import socket; l=socket.socket(); l.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1); "
    "l.bind(('0.0.0.0',7900)); l.listen(); print('listening',flush=True); s,_=l.accept(); "
    "s.setsockopt(socket.SOL_SOCKET,socket.SO_KEEPALIVE,1); "
    "s.setsockopt(socket.IPPROTO_TCP,socket.TCP_KEEPIDLE,2); "
    "s.setsockopt(socket.IPPROTO_TCP,socket.TCP_KEEPINTVL,1); "
    "s.setsockopt(socket.IPPROTO_TCP,socket.TCP_KEEPCNT,3); print('accepted',flush=True)\n"
    "try: s.recv(1)\n"
    "except OSError as e: print('server recv:', e.strerror, flush=True)"]
print('$ ' + shlex.join(server_command), flush=True)
server = subprocess.Popen(server_command, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                          text=True, bufsize=1)
client = None
try:
    ready, _, _ = select.select([server.stdout], [], [], 5)
    if not ready or server.stdout.readline().strip() != 'listening':
        raise RuntimeError('drill listener did not start')
    client_command = COMPOSE + ['exec', '-T', 'gate1', 'python3', '-u', '-c',
        "import socket,time; s=socket.create_connection(('10.77.20.10',7900)); "
        "print(s.getsockname()[1],flush=True); time.sleep(30)"]
    print('$ ' + shlex.join(client_command), flush=True)
    client = subprocess.Popen(client_command, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                              text=True, bufsize=1)
    ready, _, _ = select.select([client.stdout], [], [], 5)
    if not ready:
        raise RuntimeError('gate connection did not open')
    port = int(client.stdout.readline().strip())
    if server.stdout.readline().strip() != 'accepted':
        raise RuntimeError('drill listener did not accept')
    print(f'gate_ephemeral_port={port} connected_at={stamp()}')
    drop = ['exec', '-T', 'gate1', 'iptables', '-I', 'OUTPUT', '-p', 'tcp',
            '-d', '10.77.20.10', '--sport', str(port), '-j', 'DROP']
    print(run(*drop).stdout, end='')
    started = time.monotonic()
    print(f'network_cut_at={stamp()}')
    closed = False
    for sample in range(24):
        state = run('exec', '-T', 'hub', 'ss', '-tio', 'state', 'established',
                    '( sport = :7900 )').stdout
        lines = state.splitlines()
        matching = []
        for index, line in enumerate(lines):
            if f':{port}' in line:
                matching = lines[index:index + 2]
                break
        print(f'sample={sample} time={stamp()} elapsed_s={time.monotonic()-started:.3f}')
        print('\n'.join(matching) if matching else 'connection=closed')
        if not matching:
            closed = True
            break
        time.sleep(.5)
    if not closed:
        raise RuntimeError('keepalive did not close connection')
    duration = time.monotonic() - started
    if duration < 2:
        raise RuntimeError(f'connection closed before keepalive timeout: {duration:.3f}s')
    print(f'closed_after_s={duration:.3f} expected_about_s=5')
    print(server.stdout.readline().strip())
finally:
    run('exec', '-T', 'gate1', 'iptables', '-D', 'OUTPUT', '-p', 'tcp',
        '-d', '10.77.20.10', '--sport', str(port) if 'port' in locals() else '0',
        '-j', 'DROP', check=False)
    for process in (client, server):
        if process is None:
            continue
        process.terminate()
        try:
            process.wait(timeout=2)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()
