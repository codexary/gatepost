#!/usr/bin/env python3
"""Generate synthetic sorted Gatepost v1 records."""
import argparse
import struct

parser = argparse.ArgumentParser()
parser.add_argument("path")
parser.add_argument("--count", type=int, default=500_000)
args = parser.parse_args()
if not 0 <= args.count <= 10_000_000:
    parser.error("count out of range")
with open(args.path, "wb") as output:
    output.write(struct.pack("<8sQI12s", b"GPST0001", args.count, 128, bytes(12)))
    for index in range(args.count):
        barcode = f"GP-{index:012d}".encode("ascii")
        output.write(struct.pack("<32sI92s", barcode, 0, bytes(92)))
