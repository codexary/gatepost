#!/usr/bin/env python3
"""The status list must match the ticket snapshot used by hub decisions."""

from pathlib import Path
import subprocess
import sys
import tempfile

from hub_ticket_support import (SetupError, expected_etag, http_get, keys,
                                running_hub, scan, sign_range)


def main(hub_binary, signer):
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        secret, keyring = keys(root, signer)
        a = sign_range(root, signer, secret, 'a', 0, 100)
        b = sign_range(root, signer, secret, 'b', 50, 150)
        source = root / 'hub-start.txt'
        source.write_bytes(a)
        original_inode = source.stat().st_ino
        with running_hub(root, hub_binary, source, keyring) as (_, port):
            with source.open('r+b') as output:
                output.write(b)
                output.truncate()
                output.flush()
            if source.stat().st_ino != original_inode:
                raise SetupError('source inode changed during in-place rewrite')
            status, headers, body = http_get(8081, '/tickets')
            if status != 200:
                raise SetupError(f'/tickets returned HTTP {status}')
            b_only = scan(port, b.splitlines(keepends=True)[70])
            a_only = scan(port, a.splitlines(keepends=True)[10])
            decisions_ok = b_only == 'REJECT' and a_only == 'ACCEPT'

            if body == b and decisions_ok:
                print('result: /tickets served the changed file while the hub decides '
                      'with the list it loaded', flush=True)
                list_ok = False
            elif body == a and headers.get('etag') == expected_etag(a):
                print('result: ok /tickets serves the list the hub decides with', flush=True)
                list_ok = True
            elif body == a:
                print('result: /tickets served the loaded list with the wrong ETag', flush=True)
                list_ok = False
            elif body == b:
                print('result: /tickets served the changed file with unexpected decisions',
                      flush=True)
                list_ok = False
            else:
                print('result: /tickets served bytes matching neither list', flush=True)
                list_ok = False

            print('result: ok decisions use the loaded list' if decisions_ok else
                  f'result: decisions changed with the file (B-only={b_only}, '
                  f'A-only={a_only})', flush=True)
            return 0 if list_ok and decisions_ok else 1


if __name__ == '__main__':
    try:
        if len(sys.argv) != 3:
            raise SetupError('usage: test_hub_served_list.py <gate-hub-test> <ticket_sign>')
        sys.exit(main(sys.argv[1], sys.argv[2]))
    except (SetupError, OSError, subprocess.SubprocessError, ValueError) as exc:
        print(f'setup error: {exc}', flush=True)
        sys.exit(2)
