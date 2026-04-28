"""A reload requested during a background sync must start another sync."""
import os
import select
import signal
import subprocess
import sys
import tempfile
import time


class EventReader:
    def __init__(self, stream):
        self.fd = stream.fileno()
        self.pending = b""

    def wait_line(self, text, deadline=20):
        end = time.monotonic() + deadline
        while time.monotonic() < end:
            while b"\n" in self.pending:
                line, self.pending = self.pending.split(b"\n", 1)
                if text.encode() in line:
                    return line.decode()
            ready, _, _ = select.select([self.fd], [], [], max(0, end - time.monotonic()))
            if not ready:
                break
            chunk = os.read(self.fd, 4096)
            if not chunk:
                break
            self.pending += chunk
        raise AssertionError(f"timed out waiting for {text}")


def main():
    with tempfile.TemporaryDirectory() as directory:
        tickets = os.path.join(directory, "tickets")
        with open(tickets, "w", encoding="ascii") as output:
            for i in range(5000):
                output.write(f"GP-{i:012d}\n")
        daemon = subprocess.Popen([sys.argv[1], tickets, os.path.join(directory, "scans"),
                                   "background"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                  text=True, bufsize=1)
        events = EventReader(daemon.stderr)
        try:
            daemon.stdin.write("GP-000000000000\n")
            daemon.stdin.flush()
            assert daemon.stdout.readline() == "ACCEPT\n"
            os.kill(daemon.pid, signal.SIGHUP)
            events.wait_line("state=child_started")
            os.kill(daemon.pid, signal.SIGHUP)
            events.wait_line("state=background_complete")
            events.wait_line("state=child_started")
            events.wait_line("state=background_complete")
        finally:
            daemon.send_signal(signal.SIGTERM)
            daemon.communicate(timeout=10)
        assert daemon.returncode == 0, daemon.returncode
    print("sync pending: two completed builds")


if __name__ == "__main__":
    main()
