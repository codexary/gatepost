#!/usr/bin/env python3
"""Check the data-centre season list against the gate's signature verifier."""
from contextlib import contextmanager
from hashlib import sha256
from http.client import HTTPConnection, HTTPSConnection
from pathlib import Path
import socket
import ssl
import subprocess
import sys
import tempfile
import time
import unittest

SIGNER, VERIFIER, STUB = map(Path, sys.argv[1:4])
SOURCE = STUB.resolve().parent.parent
sys.argv[1:] = []


def free_port():
    with socket.socket() as peer:
        peer.bind(('127.0.0.1', 0))
        return peer.getsockname()[1]


def request(port, path, headers=None, context=None):
    if context is None:
        client = HTTPConnection('127.0.0.1', port, timeout=5)
    else:
        client = HTTPSConnection('api.elsworne.example', port, context=context, timeout=5)
        client._create_connection = lambda address, timeout, source_address=None: socket.create_connection(
            ('127.0.0.1', port), timeout=timeout, source_address=source_address)
    try:
        client.request('GET', path, headers=headers or {})
        response = client.getresponse()
        return response.status, dict(response.getheaders()), response.read()
    finally:
        client.close()


@contextmanager
def running_stub(root, data, certs, plain, tls, key=None):
    log_path = root / ('signed-stub.log' if key else 'plain-stub.log')
    command = [sys.executable, str(STUB), '--data', str(data),
               '--plain-port', str(plain), '--tls-port', str(tls),
               '--credentials-dir', str(certs / 'dc')]
    if key:
        command += ['--season-key', str(key), '--season-count', '2000',
                    '--season-signer', str(SIGNER)]
    with log_path.open('wb') as log:
        process = subprocess.Popen(command, stdout=subprocess.DEVNULL, stderr=log)
        try:
            deadline = time.monotonic() + 10
            while time.monotonic() < deadline:
                if process.poll() is not None:
                    raise AssertionError(f'stub exited: {log_path.read_text()}')
                try:
                    with socket.create_connection(('127.0.0.1', plain), timeout=.2):
                        break
                except OSError:
                    time.sleep(.05)
            else:
                raise AssertionError('stub did not bind its plain port')
            yield log_path
        finally:
            process.terminate()
            try:
                process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait(timeout=3)


class SeasonPublish(unittest.TestCase):
    def test_signed_list(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            public, secret = root / 'public.hex', root / 'secret.hex'
            subprocess.run([str(SIGNER), 'keygen', str(public), str(secret)],
                           check=True, capture_output=True, timeout=5)
            keyring = root / 'tickets-public.txt'
            keyring.write_text('season1:' + public.read_text(encoding='ascii'),
                               encoding='ascii')
            certs = root / 'certs'
            subprocess.run(['sh', str(SOURCE / 'lab/device-certs.sh'), str(certs)],
                           check=True, capture_output=True, timeout=15)
            data = root / 'tickets.gpb'
            data.write_bytes(b'GPST0001' + bytes(64))
            plain = free_port()
            tls = free_port()
            while tls == plain:
                tls = free_port()
            with running_stub(root, data, certs, plain, tls, secret) as log:
                status, headers, body = request(plain, '/season.txt')
                self.assertEqual(status, 200)
                etag = '"' + sha256(body).hexdigest() + '"'
                self.assertEqual(headers['ETag'], etag)
                self.assertEqual(headers['Content-Type'], 'text/plain; charset=us-ascii')
                self.assertEqual(headers['Content-Length'], str(len(body)))
                self.assertEqual(headers['Accept-Ranges'], 'bytes')
                lines = body.splitlines(keepends=True)
                self.assertEqual(len(lines), 2000)
                self.assertTrue(body.endswith(b'\n'))
                listing = root / 'season.txt'
                listing.write_bytes(body)
                verified = subprocess.run([str(VERIFIER), str(keyring), 'event7',
                                           str(listing)], capture_output=True, text=True,
                                          timeout=5)
                self.assertEqual((verified.returncode, verified.stdout), (0, 'verified=2000\n'))
                self.assertRegex(log.read_text(),
                                 r'time=\d+ level=INFO event=season state=published '
                                 r'count=2000 bytes=\d+ sign_ms=\d+')

                csv = root / 'first.csv'
                csv.write_text('event7,GP-000000000000,seat-0\n', encoding='ascii')
                first = subprocess.check_output([str(SIGNER), 'sign', str(secret),
                                                 'season1', str(csv)], timeout=5)
                self.assertEqual(lines[0], first)

                target = 37
                for label, old, new in (('signature', lines[target][-2:-1],
                                         b'0' if lines[target][-2:-1] != b'0' else b'1'),
                                        ('ticket', b'GP-', b'GQ-'),
                                        ('event', b'event7', b'fvent7')):
                    with self.subTest(field=label):
                        changed = lines.copy()
                        line = lines[target]
                        self.assertIn(old, line)
                        if label == 'signature':
                            changed[target] = line[:-2] + new + line[-1:]
                            self.assertEqual(len(changed[target]), len(line))
                            self.assertEqual([index for index, (before, after) in
                                              enumerate(zip(line, changed[target])) if before != after],
                                             [len(line) - 2])
                        else:
                            position = line.index(old)
                            field = 3 if label == 'ticket' else 2
                            self.assertEqual(line[:position].count(b'|'), field)
                            self.assertEqual(line[:position + len(old)].count(b'|'), field)
                            changed[target] = line.replace(old, new, 1)
                        listing.write_bytes(b''.join(changed))
                        result = subprocess.run([str(VERIFIER), str(keyring), 'event7',
                                                 str(listing)], capture_output=True, text=True,
                                                timeout=5)
                        self.assertEqual(result.returncode, 1)
                        self.assertEqual(result.stdout,
                                         f'line={target + 1} reason=signature_invalid\n')

                status, cached, cached_body = request(plain, '/season.txt',
                                                       {'If-None-Match': etag})
                self.assertEqual((status, cached['ETag'], cached['Content-Length'], cached_body),
                                 (304, etag, '0', b''))
                status, ranged, suffix = request(plain, '/season.txt', {'Range': 'bytes=100-',
                                                                          'If-Range': etag})
                self.assertEqual((status, suffix), (206, body[100:]))
                self.assertEqual(ranged['Content-Range'], f'bytes 100-{len(body)-1}/{len(body)}')
                self.assertEqual(ranged['Content-Length'], str(len(body) - 100))
                status, unsatisfied, empty = request(plain, '/season.txt',
                                                      {'Range': f'bytes={len(body)}-',
                                                       'If-Range': etag})
                self.assertEqual((status, unsatisfied['Content-Range'], empty),
                                 (416, f'bytes */{len(body)}', b''))

                status, binary_headers, binary = request(plain, '/tickets.gpb')
                self.assertEqual((status, binary), (200, data.read_bytes()))
                self.assertEqual(binary_headers['ETag'],
                                 '"' + sha256(binary).hexdigest() + '"')
                self.assertEqual(binary_headers['Content-Type'], 'application/octet-stream')
                status, chunked_headers, chunked_body = request(plain, '/tickets-chunked.gpb')
                self.assertEqual((status, chunked_body), (200, binary))
                self.assertEqual(chunked_headers['Transfer-Encoding'], 'chunked')
                self.assertEqual(chunked_headers['ETag'], binary_headers['ETag'])

                context = ssl.create_default_context(cafile=str(certs / 'dc/ca.pem'))
                context.load_cert_chain(str(certs / 'hub/chain.pem'),
                                        str(certs / 'hub/key.pem'))
                tls_status, tls_headers, tls_body = request(tls, '/season.txt', context=context)
                self.assertEqual((tls_status, tls_headers['ETag'], tls_body), (200, etag, body))

            other_plain = free_port()
            other_tls = free_port()
            while other_tls == other_plain:
                other_tls = free_port()
            with running_stub(root, data, certs, other_plain, other_tls):
                self.assertEqual(request(other_plain, '/season.txt')[0], 404)
                old_status, old_headers, old_body = request(other_plain, '/tickets.gpb')
                self.assertEqual((old_status, old_body), (200, data.read_bytes()))
                self.assertEqual(old_headers['ETag'],
                                 '"' + sha256(old_body).hexdigest() + '"')

            failed = subprocess.run([sys.executable, str(STUB), '--data', str(data),
                                     '--credentials-dir', str(certs / 'dc'),
                                     '--plain-port', str(free_port()),
                                     '--tls-port', str(free_port()),
                                     '--season-key', str(root / 'missing.hex'),
                                     '--season-count', '1', '--season-signer', str(SIGNER)],
                                    capture_output=True, text=True, timeout=5)
            self.assertNotEqual(failed.returncode, 0)
            self.assertIn('season signing failed:', failed.stderr)


if __name__ == '__main__':
    unittest.main(verbosity=2)
