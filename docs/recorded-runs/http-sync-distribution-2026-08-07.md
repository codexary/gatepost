# HTTP ticket list distribution, 2026-08-07

- Run by: Noah Williams
- Commit: `070fbae8b1ed9ba2a8d95e0bb91a2dff643d60f2` (`docs(lab): record ETag recovery verification`) for the first block; `7a4259687f566d72bf6992f0d0a7c755770b536b` (`fix(http): let gates fetch lists from a hub reached by address`) for the second block
- Commands, from the repository root: `sh lab/http-sync-install.sh`, then `docker compose exec -T gate1 sha256sum /src/lab/tickets.txt`, then `docker compose exec -T gate1 cat /src/lab/tickets.txt.etag`, then `docker compose exec -T gate2 sha256sum /src/lab/tickets.txt`, then `docker compose exec -T gate2 cat /src/lab/tickets.txt.etag`, then `docker compose exec -T gate1 curl -sS -o /dev/null -D - http://10.77.20.10:8081/tickets`; from `lab/`; the first block is the check before the fix, the second the run after it (where `sh lab/http-sync-install.sh` comes first)
- Output: First block: the hub's data-centre sync lines, the gates' ticket lines, the list checksums and ETags and the hub's response headers before the fix. Second block: the same checks after the fix.

The output lines are shown as printed.
输出各行照原样列出。

```text
level=INFO event=dc_sync state=available
$ docker compose exec -T gate1 sha256sum /src/lab/tickets.txt
b07f340ff50aed34cf7dad276b8a108b3b836fef6e8b363ba917ec54e959ddbe  /src/lab/tickets.txt
$ docker compose exec -T gate1 cat /src/lab/tickets.txt.etag
cat: /src/lab/tickets.txt.etag: No such file or directory
$ docker compose exec -T gate2 sha256sum /src/lab/tickets.txt
b07f340ff50aed34cf7dad276b8a108b3b836fef6e8b363ba917ec54e959ddbe  /src/lab/tickets.txt
$ docker compose exec -T gate2 cat /src/lab/tickets.txt.etag
cat: /src/lab/tickets.txt.etag: No such file or directory
HTTP/1.1 400 Bad Request
Content-Type: text/plain
Content-Length: 12
Connection: close
```

```text
hub etag="b07f340ff50aed34cf7dad276b8a108b3b836fef6e8b363ba917ec54e959ddbe"
gate1 etag="b07f340ff50aed34cf7dad276b8a108b3b836fef6e8b363ba917ec54e959ddbe"
gate2 etag="b07f340ff50aed34cf7dad276b8a108b3b836fef6e8b363ba917ec54e959ddbe"
level=INFO event=dc_sync state=available
level=WARN event=ticket_fetch state=failed http=0 curl=28
level=INFO event=ticket_fetch state=recovered
level=WARN event=ticket_fetch state=failed http=0 curl=28
level=INFO event=ticket_fetch state=recovered
$ docker compose exec -T gate1 sha256sum /src/lab/tickets.txt
b07f340ff50aed34cf7dad276b8a108b3b836fef6e8b363ba917ec54e959ddbe  /src/lab/tickets.txt
$ docker compose exec -T gate2 sha256sum /src/lab/tickets.txt
b07f340ff50aed34cf7dad276b8a108b3b836fef6e8b363ba917ec54e959ddbe  /src/lab/tickets.txt
HTTP/1.1 304 Not Modified
Content-Type: application/octet-stream
Content-Length: 0
ETag: "b07f340ff50aed34cf7dad276b8a108b3b836fef6e8b363ba917ec54e959ddbe"
Accept-Ranges: bytes
Connection: close
```
