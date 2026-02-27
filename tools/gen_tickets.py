#!/usr/bin/env python3
"""Generate synthetic ticket barcodes; no real customer data."""
import argparse
p = argparse.ArgumentParser()
p.add_argument('count', type=int)
p.add_argument('output')
a = p.parse_args()
if a.count < 0:
    p.error('count must be nonnegative')
with open(a.output, 'w', encoding='ascii') as f:
    for i in range(a.count):
        f.write(f'GP-{i:012d}\n')
