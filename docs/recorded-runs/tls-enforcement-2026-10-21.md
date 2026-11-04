# TLS enforcement, 2026-10-21

- Run by: Yuki Tanaka
- Commit: `9d3c5c7f2e651d3c26e7c40d9bee3a50fc210fcc` (`feat(security): require device certificates outside test builds`)
- Commands, from the repository root: `docker run --rm --security-opt seccomp=unconfined -v "$(pwd):/src" -w /src gatepost-build:current sh -c 'unset GATEPOST_TLS_CA GATEPOST_TLS_CERT GATEPOST_TLS_KEY; timeout 5 build/debug/gate-hub lab/keys/generated/tickets.txt 19070 pool; r=$?; echo "production exit $r"; exit 0'`, then `docker run --rm --security-opt seccomp=unconfined -v "$(pwd):/src" -w /src gatepost-build:current sh -c 'unset GATEPOST_TLS_CA GATEPOST_TLS_CERT GATEPOST_TLS_KEY; timeout 3 build/debug/gate-hub-test lab/keys/generated/tickets.txt 19071 pool; r=$?; echo "test build exit $r"; test "$r" -eq 124'`
- Output: Startup lines of the release build, then of the test build.

Log lines omit the leading `time=` field.
日志省去行首的 `time=` 字段。

```text
level=ERROR event=startup state=failed reason=tls_required
production exit 1
level=INFO event=gate_listener state=plaintext
listening=127.0.0.1:19071 mode=pool workers=8 queue=64
test build exit 124
```
