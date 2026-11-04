# Data-centre client certificate, 2026-10-20

- Run by: Ben Carter
- Commit: `ac887d3d90d50695f1929bd72f53c2ea3156bac1` (`feat(security): require the hub's client certificate for data-centre sync`)
- Commands, from the repository root: `docker compose -f lab/compose.yaml exec -T hub sh -c 'curl -sS --noproxy "*" --max-time 10 --cacert /etc/gatepost/tls/ca.pem -o /dev/null -w "without certificate HTTP %{http_code}\n" https://api.elsworne.example:8443/tickets.gpb; r=$?; echo "without certificate curl exit $r"; exit 0'`, then `docker compose -f lab/compose.yaml exec -T hub sh -c 'curl -sS --noproxy "*" --max-time 10 --cacert /etc/gatepost/tls/ca.pem --cert /etc/gatepost/tls/chain.pem --key /etc/gatepost/tls/key.pem -o /dev/null -w "with hub certificate HTTP %{http_code}\n" https://api.elsworne.example:8443/tickets.gpb; r=$?; echo "with hub certificate curl exit $r"; exit "$r"'`
- Output: The request without a client certificate, then the request with the hub's certificate.

The output lines are shown as printed.
输出各行照原样列出。

```text
curl: (55) getpeername() failed with errno 107: Transport endpoint is not connected
without certificate HTTP 000
without certificate curl exit 55
with hub certificate HTTP 200
with hub certificate curl exit 0
```
