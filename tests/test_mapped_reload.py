"""Mapped ticket reloads keep admitted tickets used and report a truncated list."""
import os
import signal
import struct
import subprocess
import sys
import tempfile
import time


def main():
    with tempfile.TemporaryDirectory() as directory:
        path = os.path.join(directory, "tickets.gpb")
        with open(path, "wb") as output:
            output.write(b"GPST0001" + struct.pack("<Q", 1) + struct.pack("<I", 128) + bytes(12))
            output.write(b"GP-000000000000\0".ljust(128, b"\0"))
        daemon = subprocess.Popen([sys.argv[1], path], stdin=subprocess.PIPE,
                                  stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        try:
            daemon.stdin.write("GP-000000000000\n")
            daemon.stdin.flush()
            first = daemon.stdout.readline().strip()
            os.kill(daemon.pid, signal.SIGHUP)
            time.sleep(0.2)
            daemon.stdin.write("GP-000000000000\n")
            daemon.stdin.flush()
            second = daemon.stdout.readline().strip()
            assert (first, second) == ("ACCEPT", "REJECT"), (first, second)
        finally:
            daemon.send_signal(signal.SIGTERM)
            daemon.communicate(timeout=10)

    with tempfile.TemporaryDirectory() as directory:
        path = os.path.join(directory, "tickets.gpb")
        with open(path, "wb") as output:
            output.write(b"GPST0001" + struct.pack("<Q", 500000) + struct.pack("<I", 128) + bytes(12))
            for number in range(500000):
                output.write((b"GP-%012d\0" % number).ljust(128, b"\0"))
        daemon = subprocess.Popen([sys.argv[1], path], stdin=subprocess.PIPE,
                                  stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        try:
            daemon.stdin.write("GP-000000000000\n")
            daemon.stdin.flush()
            assert daemon.stdout.readline().strip() == "ACCEPT"
            replacement = os.path.join(directory, "replacement.gpb")
            with open(replacement, "wb") as output:
                output.write(b"GPST0001" + struct.pack("<Q", 400000) + struct.pack("<I", 128) + bytes(12))
                for number in range(400000):
                    output.write((b"GP-%012d\0" % number).ljust(128, b"\0"))
            os.replace(replacement, path)
            os.kill(daemon.pid, signal.SIGHUP)
            time.sleep(0.2)
            daemon.stdin.write("GP-000000000000\n")
            daemon.stdin.flush()
            assert daemon.stdout.readline().strip() == "REJECT"
        finally:
            daemon.send_signal(signal.SIGTERM)
            _, errors = daemon.communicate(timeout=10)
        assert "ticket store exceeds 128 MiB device budget" in errors, errors

    with tempfile.TemporaryDirectory() as directory:
        path = os.path.join(directory, "tickets.gpb")
        with open(path, "wb") as output:
            output.write(b"GPST0001" + struct.pack("<Q", 1) + struct.pack("<I", 128) + bytes(12))
            output.write(b"GP-000000000000\0".ljust(128, b"\0"))
        daemon = subprocess.Popen([sys.argv[1], path], stdin=subprocess.PIPE,
                                  stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        try:
            daemon.stdin.write("GP-000000000000\n")
            daemon.stdin.flush()
            assert daemon.stdout.readline().strip() == "ACCEPT"
            replacement = os.path.join(directory, "truncated.gpb")
            with open(replacement, "wb") as output:
                output.write(b"GPST0001" + struct.pack("<Q", 1) + struct.pack("<I", 128) + bytes(12))
                output.write(b"GP-000000000000\0".ljust(64, b"\0"))
            os.replace(replacement, path)
            os.kill(daemon.pid, signal.SIGHUP)
            time.sleep(0.2)
            daemon.stdin.write("GP-000000000000\n")
            daemon.stdin.flush()
            assert daemon.stdout.readline().strip() == "REJECT"
        finally:
            daemon.send_signal(signal.SIGTERM)
            _, errors = daemon.communicate(timeout=10)
        assert "ticket reload: Invalid argument" in errors, errors


if __name__ == "__main__":
    main()
