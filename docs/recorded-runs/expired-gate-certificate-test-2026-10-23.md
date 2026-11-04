# Expired gate certificate test, 2026-10-23

- Run by: Mateo Rossi
- Commit: `f0c329a4ec0c3fdb698c75216b78542280b43a7a` (`feat(lab): refuse device certificates that are about to expire`) for the first block; `01caba5068a32b3942f429af8763b319974caed5` (`fix(gated): name the hub's rejection when it arrives after the handshake`) for the second block
- Commands, from the repository root: `ctest --preset debug -R "^gated_tls$" --output-on-failure`; in the build container after `./scripts/dev.sh build debug`, first on the commit that refuses certificates about to expire, then on the fix
- Output: First block: the run on the first commit (exit status 8). Second block: the run on the fix.

Log lines omit the leading `time=` field.
日志省去行首的 `time=` 字段。

```text
Test project /src/build/debug
    Start 15: gated_tls
1/1 Test #15: gated_tls ........................***Failed   53.09 sec
F............................
======================================================================
FAIL: test_expired_own_certificate_rejected_after_handshake (__main__.GatedTLS.test_expired_own_certificate_rejected_after_handshake)
----------------------------------------------------------------------
Traceback (most recent call last):
  File "/src/tests/test_gated_tls.py", line 703, in test_expired_own_certificate_rejected_after_handshake
    self.assert_offline(gate, b'rejected_by_peer')
  File "/src/tests/test_gated_tls.py", line 621, in assert_offline
    gate.wait_for_log(b'event=hub_link gate=gate1 state=offline reason=' + reason + b'\n')
  File "/src/tests/test_gated_tls.py", line 116, in wait_for_log
    assert remaining > 0, f'missing {needle!r}: {self.logs!r}'
           ^^^^^^^^^^^^^
AssertionError: missing b'event=hub_link gate=gate1 state=offline reason=rejected_by_peer\n': b'level=ERROR event=tls_certificate state=expired\nlevel=INFO event=hub_transport gate=gate1 state=tls\nlevel=WARN event=ticket_fetch state=failed http=0 curl=37 reason=other\nlevel=WARN event=hub_link gate=gate1 state=offline reason=timeout\n'

----------------------------------------------------------------------
Ran 29 tests in 53.055s

FAILED (failures=1)


0% tests passed, 1 tests failed out of 1

Total Test time (real) =  53.09 sec

The following tests FAILED:
	 15 - gated_tls (Failed)
Errors while running CTest
```

```text
Test project /src/build/debug
    Start 15: gated_tls
1/1 Test #15: gated_tls ........................   Passed   47.94 sec

100% tests passed, 0 tests failed out of 1

Total Test time (real) =  47.94 sec
```
