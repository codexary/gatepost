#!/bin/sh
set -eu
cd "$(dirname "$0")"
mkdir -p captures/http-sync
{
  docker compose exec -T hub uname -srm
  echo "$ curl -sS -i --http1.1 -H 'Host: hub.venue.lan' http://10.77.20.10:8081/status"
  docker compose exec -T hub curl -sS -i --http1.1 -H 'Host: hub.venue.lan' \
      http://10.77.20.10:8081/status
  echo '$ raw HTTP/1.1 requests'
  docker compose exec -T hub python3 - <<'PY'
import socket
cases = {
    'missing_host': b'GET /status HTTP/1.1\r\n\r\n',
    'duplicate_host': b'GET /status HTTP/1.1\r\nHost: hub.venue.lan\r\nHost: other.venue.lan\r\n\r\n',
    'wrong_host': b'GET /status HTTP/1.1\r\nHost: wrong.example\r\n\r\n',
    'valid_host': b'GET /status HTTP/1.1\r\nHost: hub.venue.lan\r\n\r\n',
    'unknown_path': b'GET /nope HTTP/1.1\r\nHost: hub.venue.lan\r\n\r\n',
    'post_method': b'POST /status HTTP/1.1\r\nHost: hub.venue.lan\r\nContent-Length: 0\r\n\r\n',
}
for name, request in cases.items():
    with socket.create_connection(('10.77.20.10', 8081), timeout=3) as peer:
        peer.sendall(request)
        response = bytearray()
        while chunk := peer.recv(4096):
            response += chunk
    status = bytes(response).split(b'\r\n', 1)[0].decode()
    headers, body = bytes(response).split(b'\r\n\r\n', 1)
    length = next(int(line.split(b':', 1)[1]) for line in headers.split(b'\r\n')
                  if line.lower().startswith(b'content-length:'))
    print(f'{name}: {status}; body_bytes={len(body)}; content_length={length}')
    assert len(body) == length
    expected = {'valid_host': '200 OK', 'unknown_path': '404 Not Found',
                'post_method': '405 Method Not Allowed'}.get(name, '400 Bad Request')
    assert status.endswith(expected)
PY
} | tee captures/http-sync/status.txt
