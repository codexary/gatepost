#!/usr/bin/env python3
"""Measure stop latency for each scanner backend.

Run inside the Linux build container with gdb installed:
    python3 lab/sigterm_latency.py build/debug/gated 50

random: Measure from SIGTERM to supervisor exit at random moments with an idle reader.
window: Use gdb to stop the reader at device_scanner_next, after its stop check
and before poll, then queue SIGTERM and detach. Measure from the timestamp just
before detach to reader exit (including a zombie awaiting reaping).

Results are in milliseconds. Each backend gets the requested number of random
trials and max(5, trials // 10) window trials.
"""

import os
import pty
import random
import signal
import socket
import statistics
import subprocess
import sys
import tempfile
import threading
import time


gated_path, trials = sys.argv[1], int(sys.argv[2])
temp_dir = tempfile.mkdtemp()
tickets_path = os.path.join(temp_dir, "tickets.txt")
open(tickets_path, "w").write("GP-000000000000\n")


def start_idle_simulator():
    server = socket.socket()
    server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    server.bind(("127.0.0.1", 0))
    server.listen(16)
    connections = []

    def accept_connections():
        while True:
            connection, _ = server.accept()
            connections.append(connection)  # Keep the scanner idle: no reads or writes.

    threading.Thread(target=accept_connections, daemon=True).start()
    return server.getsockname()[1]


simulator_port = start_idle_simulator()
unreachable_socket = socket.socket()
unreachable_socket.bind(("127.0.0.1", 0))
unreachable_port = unreachable_socket.getsockname()[1]
unreachable_socket.close()
pty_master, pty_slave = pty.openpty()
tty_path = os.ttyname(pty_slave)
backends = {
    "stdin": "stdin",
    "tty": f"tty:{tty_path}",
    "sim-connected": f"sim:127.0.0.1:{simulator_port}",
    "sim-unreachable": f"sim:127.0.0.1:{unreachable_port}",
}


def start_gated(scanner_spec):
    supervisor = subprocess.Popen(
        [gated_path, "--scanner", scanner_spec, tickets_path],
        stdin=subprocess.PIPE,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )
    for _ in range(300):
        children = open(
            f"/proc/{supervisor.pid}/task/{supervisor.pid}/children"
        ).read().split()
        if children:
            return supervisor, int(children[0])
        time.sleep(0.01)
    raise SystemExit("reader not started")


def has_exited(pid):
    try:
        return open(f"/proc/{pid}/stat").read().split(") ")[1][0] == "Z"
    except FileNotFoundError:
        return True


def print_summary(backend_name, mode, samples):
    samples = sorted(seconds * 1000 for seconds in samples)
    print(
        f"{backend_name:16} {mode:6} n={len(samples):3} min={samples[0]:6.1f} "
        f"median={statistics.median(samples):6.1f} "
        f"max={samples[-1]:6.1f} ms  over_150ms={sum(milliseconds > 150 for milliseconds in samples)}",
        flush=True,
    )


for backend_name, scanner_spec in backends.items():
    samples = []
    for _ in range(trials):
        supervisor, _ = start_gated(scanner_spec)
        time.sleep(0.3 + random.random() * 0.2)
        started_at = time.monotonic()
        supervisor.send_signal(signal.SIGTERM)
        try:
            supervisor.wait(timeout=10)
        except subprocess.TimeoutExpired:
            supervisor.kill()
            supervisor.wait()
            samples.append(10.0)
            continue
        samples.append(time.monotonic() - started_at)
    print_summary(backend_name, "random", samples)

    window_samples = []
    for _ in range(max(5, trials // 10)):
        supervisor, reader_pid = start_gated(scanner_spec)
        time.sleep(0.3)
        timestamp_path = os.path.join(temp_dir, "t0")
        subprocess.run(
            [
                "gdb", "-q", "-p", str(reader_pid), "-batch",
                "-ex", "handle SIGTERM nostop noprint pass",
                "-ex", "break device_scanner_next",
                "-ex", "continue",
                "-ex", "delete",
                "-ex", f"shell kill -TERM {reader_pid}",
                "-ex", f"shell python3 -c 'import time;print(time.time())' > {timestamp_path}",
                "-ex", "detach",
            ],
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
            check=True,
        )
        while not has_exited(reader_pid):
            if time.time() - float(open(timestamp_path).read()) > 10:
                break
            time.sleep(0.001)
        window_samples.append(time.time() - float(open(timestamp_path).read()))
        supervisor.send_signal(signal.SIGTERM)
        supervisor.wait(timeout=10)
    print_summary(backend_name, "window", window_samples)
