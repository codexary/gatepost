"""Read the calls in an `strace -f` log and stop the process strace started."""
import os
from pathlib import Path
import re
import signal
import time


def calls(trace):
    """Return every traced call as one line, in the order they finished.

    strace -f writes a call that another traced process interrupts as two lines,
    "fsync(3</path> <unfinished ...>" and "<... fsync resumed>) = 0"; join them again by
    process ID.
    """
    started, joined = {}, []
    for line in Path(trace).read_text().splitlines():
        pid, call = re.fullmatch(r'(?:(\d+)\s+)?(.*)', line).groups()
        resumed = re.match(r'<\.\.\. \w+ resumed>', call)
        if call.endswith('<unfinished ...>'):
            started[pid] = call[:-len('<unfinished ...>')]
        elif resumed:
            joined.append(started.pop(pid, '') + call[resumed.end():])
        else:
            joined.append(call)
    return joined


def directory_synced(calls, directory):
    """Index of the first successful fsync of directory, or None."""
    return next((index for index, call in enumerate(calls)
                 if call.startswith('fsync(') and f'<{directory}>' in call
                 and call.endswith('= 0')), None)


def stop_traced(tracer, timeout=3):
    """Send SIGTERM to the program strace started, then wait for strace to finish."""
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        for entry in Path('/proc').iterdir():
            if not entry.name.isdigit():
                continue
            try:
                parent = int((entry / 'stat').read_text().rsplit(')', 1)[1].split()[1])
            except (OSError, IndexError, ValueError):
                continue
            if parent == tracer.pid:
                os.kill(int(entry.name), signal.SIGTERM)
                return tracer.wait(timeout=timeout)
        time.sleep(.02)
    raise AssertionError('traced program not found')
