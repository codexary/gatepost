# Uplink reset, 2026-10-08

- Run by: Noah Williams
- Commit: `e3239a4ea5d88aa4151383b3ac43dd779c0311de` (`test(lab): show that connections opened before an uplink switch are reset`)
- Commands, from the repository root: `sh lab/uplink-reset.sh`, then `docker compose -f lab/compose.yaml logs --no-log-prefix hub`
- Output: First block: output of `sh lab/uplink-reset.sh`. Second block: the hub log of the same run.

Log lines omit the leading `time=` field.
日志省去行首的 `time=` 字段。

```text
kernel=Linux 7.0.14-linuxkit aarch64
readiness: ok
hub route: 10.77.30.10 via 10.77.20.2 dev eth0 src 10.77.20.10 uid 0 
    cache 
phase 1: fibre -> 4G
first reply HTTP/1.1 304 Not Modified
port 52236
1: the first request through the fibre answers 304: ok
capture ready for hub port 52236: ok
rules installed in 0.2 s
switched to 4G since cut after 3.9 s: level=WARN event=uplink state=4g reason=dc_unreachable_via_fibre failures=3
hub route: 10.77.30.10 via 10.77.20.3 dev eth0 src 10.77.20.10 uid 0 
    cache 
reset
RST after 0.1 s since second send: 10.77.30.10:8080 -> 10.77.20.10:52236
captured RST count: 1
2: the old connection is reset: ok
HTTP/1.1 304 Not Modified
data-centre requests from 10.77.30.3: start=0 end=1 since_switch_step=1
3: a new connection works through 4G: ok
phase 2: 4G -> fibre
first reply HTTP/1.1 304 Not Modified
port 41898
4: the first request through 4G answers 304: ok
capture ready for hub port 41898: ok
rules removed in 0.2 s
switched to fibre since removal after 4.3 s: level=INFO event=uplink state=fibre successes=5
hub route: 10.77.30.10 via 10.77.20.2 dev eth0 src 10.77.20.10 uid 0 
    cache 
reset
RST after 0.1 s since second send: 10.77.30.10:8080 -> 10.77.20.10:41898
captured RST count: 1
5: the connection opened through 4G is reset after the return: ok
HTTP/1.1 304 Not Modified
data-centre requests from 10.77.30.2: start=3 end=4 since_switch_step=1
6: a new connection works through the fibre: ok
result: 0 checks failed
```

```text
gatepost-venue-backup-router-1
gatepost-venue-dc-1
gatepost-venue-dc2-1
gatepost-venue-dhcp-1
gatepost-venue-dns-1
gatepost-venue-gate1-1
gatepost-venue-gate2-1
gatepost-venue-guest-phone-1
gatepost-venue-hub-1
gatepost-venue-mail-1
gatepost-venue-router-1
gatepost-venue-staff-laptop-1

udp server port=7001
listening=0.0.0.0:7000 mode=pool workers=8 queue=64
level=INFO event=uplink state=fibre failures_to_switch=3 successes_to_return=5 interval_ms=1000
level=INFO event=dc_dns state=resolved count=1 ttl_s=5
level=INFO event=dc_link state=connected address=10.77.30.10
level=INFO event=connection_open gate=unknown peer=10.77.10.11:51746
level=INFO event=connection_open gate=unknown peer=10.77.10.12:38262
level=INFO event=connection_close gate=gate1 peer=10.77.10.11:51746
level=INFO event=connection_close gate=gate2 peer=10.77.10.12:38262
level=INFO event=connection_open gate=unknown peer=10.77.10.11:51758
level=INFO event=connection_open gate=unknown peer=10.77.10.12:38270
level=INFO event=connection_close gate=gate1 peer=10.77.10.11:51758
level=INFO event=connection_close gate=gate2 peer=10.77.10.12:38270
level=INFO event=connection_open gate=unknown peer=10.77.10.11:51768
level=INFO event=connection_open gate=unknown peer=10.77.10.12:38272
level=INFO event=connection_close gate=gate1 peer=10.77.10.11:51768
level=INFO event=connection_close gate=gate2 peer=10.77.10.12:38272
level=INFO event=connection_open gate=unknown peer=10.77.10.11:51780
level=INFO event=connection_close gate=gate1 peer=10.77.10.11:51780
level=INFO event=connection_open gate=unknown peer=10.77.10.12:38284
level=INFO event=connection_close gate=gate2 peer=10.77.10.12:38284
level=INFO event=connection_open gate=unknown peer=10.77.10.12:38300
level=INFO event=connection_open gate=unknown peer=10.77.10.11:51784
level=INFO event=connection_close gate=gate2 peer=10.77.10.12:38300
level=INFO event=connection_close gate=gate1 peer=10.77.10.11:51784
level=INFO event=dc_sync state=available
level=INFO event=connection_open gate=unknown peer=10.77.10.11:51796
level=INFO event=connection_close gate=gate1 peer=10.77.10.11:51796
level=INFO event=connection_open gate=unknown peer=10.77.10.12:38314
level=INFO event=connection_close gate=gate2 peer=10.77.10.12:38314
level=INFO event=connection_open gate=unknown peer=10.77.10.12:38316
level=INFO event=connection_open gate=unknown peer=10.77.10.11:51800
level=INFO event=connection_close gate=gate2 peer=10.77.10.12:38316
level=INFO event=connection_close gate=gate1 peer=10.77.10.11:51800
level=INFO event=connection_open gate=unknown peer=10.77.10.11:36784
level=INFO event=connection_open gate=unknown peer=10.77.10.12:38532
level=INFO event=connection_close gate=gate1 peer=10.77.10.11:36784
level=INFO event=connection_close gate=gate2 peer=10.77.10.12:38532
level=INFO event=connection_open gate=unknown peer=10.77.10.11:36796
level=INFO event=connection_close gate=gate1 peer=10.77.10.11:36796
level=INFO event=connection_open gate=unknown peer=10.77.10.12:38542
level=INFO event=connection_close gate=gate2 peer=10.77.10.12:38542
level=INFO event=connection_open gate=unknown peer=10.77.10.11:36804
level=INFO event=connection_close gate=gate1 peer=10.77.10.11:36804
level=INFO event=connection_open gate=unknown peer=10.77.10.12:38544
level=INFO event=connection_close gate=gate2 peer=10.77.10.12:38544
level=INFO event=connection_open gate=unknown peer=10.77.10.11:36806
level=INFO event=connection_close gate=gate1 peer=10.77.10.11:36806
level=INFO event=connection_open gate=unknown peer=10.77.10.12:38554
level=INFO event=connection_close gate=gate2 peer=10.77.10.12:38554
level=WARN event=dc_link state=failed
level=WARN event=uplink state=4g reason=dc_unreachable_via_fibre failures=3
level=INFO event=connection_open gate=unknown peer=10.77.10.11:36820
level=INFO event=connection_close gate=gate1 peer=10.77.10.11:36820
level=INFO event=connection_open gate=unknown peer=10.77.10.12:38562
level=INFO event=connection_close gate=gate2 peer=10.77.10.12:38562
level=INFO event=connection_open gate=unknown peer=10.77.10.11:36826
level=INFO event=connection_close gate=gate1 peer=10.77.10.11:36826
level=INFO event=connection_open gate=unknown peer=10.77.10.12:38572
level=INFO event=connection_close gate=gate2 peer=10.77.10.12:38572
level=INFO event=connection_open gate=unknown peer=10.77.10.11:36832
level=INFO event=connection_close gate=gate1 peer=10.77.10.11:36832
level=INFO event=connection_open gate=unknown peer=10.77.10.12:38578
level=INFO event=connection_close gate=gate2 peer=10.77.10.12:38578
level=INFO event=dc_link state=connected address=10.77.30.10
level=INFO event=connection_open gate=unknown peer=10.77.10.11:36838
level=INFO event=connection_close gate=gate1 peer=10.77.10.11:36838
level=INFO event=connection_open gate=unknown peer=10.77.10.12:38588
level=INFO event=connection_close gate=gate2 peer=10.77.10.12:38588
level=INFO event=connection_open gate=unknown peer=10.77.10.12:38604
level=INFO event=connection_close gate=gate2 peer=10.77.10.12:38604
level=INFO event=connection_open gate=unknown peer=10.77.10.11:36848
level=INFO event=connection_close gate=gate1 peer=10.77.10.11:36848
level=INFO event=connection_open gate=unknown peer=10.77.10.12:38616
level=INFO event=connection_close gate=gate2 peer=10.77.10.12:38616
level=INFO event=connection_open gate=unknown peer=10.77.10.11:36856
level=INFO event=connection_close gate=gate1 peer=10.77.10.11:36856
level=INFO event=connection_open gate=unknown peer=10.77.10.11:52562
level=INFO event=connection_close gate=gate1 peer=10.77.10.11:52562
level=INFO event=connection_open gate=unknown peer=10.77.10.12:58138
level=INFO event=connection_close gate=gate2 peer=10.77.10.12:58138
```
