#!/usr/bin/env python3
"""Open N simultaneous gate connections and measure one lookup per gate."""
import argparse
import socket
import statistics
import threading
import time


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("port", type=int)
    parser.add_argument("gates", type=int)
    parser.add_argument("--ticket", default="GP-000000000000")
    args = parser.parse_args()
    if not 1 <= args.gates <= 2000:
        parser.error("gates must be 1..2000")
    ready = threading.Barrier(args.gates + 1)
    start = threading.Event()
    samples = [None] * args.gates
    errors = []

    def gate(index):
        try:
            with socket.create_connection(("127.0.0.1", args.port), timeout=10) as conn:
                ready.wait(timeout=15)
                start.wait(timeout=15)
                before = time.monotonic_ns()
                conn.sendall(f"LOOKUP {args.ticket}\n".encode())
                result = conn.recv(32)
                samples[index] = (time.monotonic_ns() - before) / 1000
                if result != b"FOUND\n":
                    errors.append(repr(result))
        except Exception as exc:
            errors.append(str(exc))
            try:
                ready.abort()
            except Exception:
                pass

    workers = [threading.Thread(target=gate, args=(i,)) for i in range(args.gates)]
    for worker in workers:
        worker.start()
    ready.wait(timeout=15)
    start.set()
    for worker in workers:
        worker.join()
    if errors:
        raise SystemExit(f"errors={errors[:5]} total={len(errors)}")
    samples.sort()

    def percentile(p):
        return samples[max(0, int((p * len(samples) + 0.999999)) - 1)]

    print(f"gates={args.gates} unit=us min={samples[0]:.1f} "
          f"p50={percentile(.50):.1f} p95={percentile(.95):.1f} "
          f"p99={percentile(.99):.1f} max={samples[-1]:.1f} "
          f"mean={statistics.mean(samples):.1f}")


if __name__ == "__main__":
    main()
