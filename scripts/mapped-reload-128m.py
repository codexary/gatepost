"""Exercise a stadium reload inside a container limited to 128 MiB."""
import os
import select
import signal
import subprocess
import sys
import tempfile
import time


def cgroup_value(name):
    with open(f"/sys/fs/cgroup/{name}", encoding="ascii") as source:
        return source.read().strip()


def faults(pid):
    with open(f"/proc/{pid}/stat", encoding="ascii") as source:
        fields = source.read().rsplit(")", 1)[1].split()
    return int(fields[7]), int(fields[9])


def scan(daemon, barcode):
    daemon.stdin.write(barcode + "\n")
    daemon.stdin.flush()
    ready, _, _ = select.select([daemon.stdout], [], [], 20)
    assert ready, "scan response timed out"
    return daemon.stdout.readline().strip()


def wait_reload(daemon):
    deadline = time.monotonic() + 30
    captured = b""
    while time.monotonic() < deadline:
        ready, _, _ = select.select([daemon.stderr], [], [], deadline - time.monotonic())
        assert ready, "reload event timed out"
        chunk = os.read(daemon.stderr.fileno(), 4096)
        assert chunk, "gate exited before reload"
        captured += chunk
        if b"event=ticket_reload" in captured and b"state=complete count=500000" in captured:
            return
    raise AssertionError(captured.decode(errors="replace"))


def main():
    generator = os.path.join("tools", "gen_binary_tickets.py")
    with tempfile.TemporaryDirectory() as directory:
        path = os.path.join(directory, "stadium.gpb")
        replacement = os.path.join(directory, "replacement.gpb")
        subprocess.run([sys.executable, generator, path, "--count", "500000"], check=True)
        daemon = subprocess.Popen(
            [sys.argv[1], path], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
            stderr=subprocess.PIPE, text=True, bufsize=1
        )
        try:
            admitted = [f"GP-{i:012d}" for i in (0, 250000, 499999)]
            for barcode in admitted:
                assert scan(daemon, barcode) == "ACCEPT"
            before = faults(daemon.pid)
            before_current = cgroup_value("memory.current")
            subprocess.run(
                [sys.executable, generator, replacement, "--count", "500000"], check=True
            )
            os.replace(replacement, path)
            os.kill(daemon.pid, signal.SIGHUP)
            wait_reload(daemon)
            after = faults(daemon.pid)
            for barcode in admitted:
                assert scan(daemon, barcode) == "REJECT"
            assert scan(daemon, "GP-000000000001") == "ACCEPT"
            after_current = cgroup_value("memory.current")
        finally:
            daemon.send_signal(signal.SIGTERM)
            daemon.communicate(timeout=20)
        assert daemon.returncode == 0, daemon.returncode
    events = dict(line.split() for line in cgroup_value("memory.events").splitlines())
    assert events.get("oom_kill") == "0", events
    print("kernel=" + os.uname().release + " machine=" + os.uname().machine)
    print("memory.max=" + cgroup_value("memory.max"))
    print("memory.current.before=" + before_current)
    print("memory.current.after=" + after_current)
    print("memory.peak=" + cgroup_value("memory.peak"))
    print(f"faults.before.minor={before[0]} major={before[1]}")
    print(f"faults.after.minor={after[0]} major={after[1]}")
    print("reload=complete admitted=preserved oom_kill=0 exit=0")


if __name__ == "__main__":
    main()
