"""An empty ticket list can be rebuilt and installed on SIGHUP."""
import os
import re
import select
import signal
import subprocess
import sys
import tempfile
import time


def wait_event(stream, event):
    deadline = time.monotonic() + 10
    pending = b""
    while time.monotonic() < deadline:
        ready, _, _ = select.select([stream], [], [], deadline - time.monotonic())
        assert ready, f"missing {event}"
        chunk = os.read(stream.fileno(), 4096)
        assert chunk, f"missing {event}"
        pending += chunk
        while b"\n" in pending:
            line, pending = pending.split(b"\n", 1)
            if event.encode() in line:
                return line
    raise AssertionError(f"missing {event}")


def main():
    with tempfile.TemporaryDirectory() as directory:
        tickets = os.path.join(directory, "tickets")
        open(tickets, "w", encoding="ascii").close()
        daemon = subprocess.Popen(
            [sys.argv[1], tickets, "inline"], stdin=subprocess.PIPE,
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, bufsize=1
        )
        try:
            daemon.stdin.write("GP-000000000001\n")
            daemon.stdin.flush()
            assert daemon.stdout.readline() == "REJECT\n"
            os.kill(daemon.pid, signal.SIGHUP)
            complete = wait_event(daemon.stderr, "state=inline_complete")
            assert re.search(
                rb"state=inline_complete rebuild_us=[0-9]+ install_us=[0-9]+$", complete
            ), complete
            daemon.stdin.write("GP-000000000001\n")
            daemon.stdin.flush()
            assert daemon.stdout.readline() == "REJECT\n"
        finally:
            daemon.send_signal(signal.SIGTERM)
            daemon.communicate(timeout=10)
        assert daemon.returncode == 0


if __name__ == "__main__":
    main()
