# Framed protocol checks, 2026-08-21

- Run by: Noah Williams
- Commit: `8c1e5caaeedba806a65b16c495846ed86feef09a` (`docs(lab): refresh framed traffic and alert captures`)
- Commands, from the repository root: `docker compose -f lab/compose.yaml exec -T gate1 python3 -c "import socket; s=socket.create_connection(('10.77.20.10',7000),2); s.sendall(b'STATS gate1\n'); print(s.recv(128).decode().strip())"`, then `docker compose -f lab/compose.yaml exec -T gate1 python3 -c "import socket,time; s=socket.create_connection(('10.77.20.10',7000),2); s.sendall(b'GT'); time.sleep(1); s.settimeout(1); print('closed by hub' if s.recv(16)==b'' else 'still open')"`
- Output: Answer to the `STATS` request, then the client traceback when the hub resets the connection after the partial frame.

The output lines are shown as printed.
输出各行照原样列出。

```text
scans=1 tickets=100
Traceback (most recent call last):
  File "<string>", line 1, in <module>
ConnectionResetError: [Errno 104] Connection reset by peer
```
