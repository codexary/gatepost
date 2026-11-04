# Uplink flap, 2026-10-08

- Run by: Noah Williams
- Commit: `44a0e9224e814fac30be40fa85481d29356a0b57` (`test(lab): show the uplink watcher switching on every lost probe`)
- Commands, from the repository root: `sh lab/uplink-flap.sh`
- Output: the output of `sh lab/uplink-flap.sh`.

Log lines omit the leading `time=` field.
日志省去行首的 `time=` 字段。

```text
kernel=Linux 7.0.14-linuxkit aarch64
readiness: ok
event=uplink state changes: 30
level=WARN event=uplink state=4g reason=dc_unreachable_via_fibre
level=INFO event=uplink state=fibre
level=WARN event=uplink state=4g reason=dc_unreachable_via_fibre
level=INFO event=uplink state=fibre
level=WARN event=uplink state=4g reason=dc_unreachable_via_fibre
level=INFO event=uplink state=fibre
level=WARN event=uplink state=4g reason=dc_unreachable_via_fibre
level=INFO event=uplink state=fibre
level=WARN event=uplink state=4g reason=dc_unreachable_via_fibre
level=INFO event=uplink state=fibre
level=WARN event=uplink state=4g reason=dc_unreachable_via_fibre
level=INFO event=uplink state=fibre
level=WARN event=uplink state=4g reason=dc_unreachable_via_fibre
level=INFO event=uplink state=fibre
level=WARN event=uplink state=4g reason=dc_unreachable_via_fibre
level=INFO event=uplink state=fibre
level=WARN event=uplink state=4g reason=dc_unreachable_via_fibre
level=INFO event=uplink state=fibre
level=WARN event=uplink state=4g reason=dc_unreachable_via_fibre
level=INFO event=uplink state=fibre
level=WARN event=uplink state=4g reason=dc_unreachable_via_fibre
level=INFO event=uplink state=fibre
level=WARN event=uplink state=4g reason=dc_unreachable_via_fibre
level=INFO event=uplink state=fibre
level=WARN event=uplink state=4g reason=dc_unreachable_via_fibre
level=INFO event=uplink state=fibre
level=WARN event=uplink state=4g reason=dc_unreachable_via_fibre
level=INFO event=uplink state=fibre
level=WARN event=uplink state=4g reason=dc_unreachable_via_fibre
level=INFO event=uplink state=fibre
1: no switch while one probe in four is lost: FAIL
hub route: 10.77.30.10 via 10.77.20.2 dev eth0 src 10.77.20.10 uid 0 
    cache 
2: the hub ends on the fibre route: ok
result: 1 checks failed
```
