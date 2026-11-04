# Uplink failover, 2026-10-08

- Run by: Noah Williams
- Commit: `c14b242ce49ae4c0ed685a2c3dc8ada35dca9313` (`fix(lab): switch uplinks only after consecutive probe failures and successes`)
- Commands, from the repository root: `sh lab/uplink-flap.sh`, then `sh lab/uplink-failover.sh`
- Output: First block: output of `sh lab/uplink-flap.sh`. Second block: output of `sh lab/uplink-failover.sh`.

Log lines omit the leading `time=` field.
日志省去行首的 `time=` 字段。

```text
kernel=Linux 7.0.14-linuxkit aarch64
readiness: ok
event=uplink state changes: 0
1: no switch while one probe in four is lost: ok
hub route: 10.77.30.10 via 10.77.20.2 dev eth0 src 10.77.20.10 uid 0 
    cache 
2: the hub ends on the fibre route: ok
result: 0 checks failed
```

```text
kernel=Linux 7.0.14-linuxkit aarch64
readiness: ok
data-centre request addresses (address count):
10.77.30.2 8
curl: (7) Failed to connect to 10.77.30.10 port 8080 after 0 ms: Couldn't connect to server
staff-laptop HTTP refused (curl status 7): ok
1: the data centre has seen only the two exits: ok
cut interface: eth0
rules installed in 0.2 s
11: eth0@if51943: <BROADCAST,MULTICAST,UP,LOWER_UP> mtu 1500 qdisc noqueue state UP mode DEFAULT group default 
    link/ether 8e:fb:f0:2f:da:73 brd ff:ff:ff:ff:ff:ff link-netnsid 0
10.77.30.0/24 dev eth0 proto kernel scope link src 10.77.30.2 
2: the cut looks like the incident; interface UP and connected route present: ok
PING 10.77.20.2 (10.77.20.2) 56(84) bytes of data.
64 bytes from 10.77.20.2: icmp_seq=1 ttl=64 time=0.047 ms

--- 10.77.20.2 ping statistics ---
1 packets transmitted, 1 received, 0% packet loss, time 0ms
rtt min/avg/max/mdev = 0.047/0.047/0.047/0.000 ms
3: the cut looks like the incident; primary next hop answers: ok
curl: (28) Connection timed out after 3001 milliseconds
4: the fibre path to the data centre is broken: ok
while cut after 3.3 s: level=WARN event=dc_link state=failed
switched to 4G after 3.4 s: level=WARN event=uplink state=4g reason=dc_unreachable_via_fibre failures=3
backup route confirmed: 10.77.30.10 via 10.77.20.3 dev eth0 src 10.77.20.10 uid 0 
    cache 
5: the hub moves to the backup: ok
while cut after 6.3 s: level=INFO event=dc_link state=connected address=10.77.30.10
cut held for 76.0 s
data-centre requests from 10.77.30.3: start=0 end=6 during_cut=6
6: the hub still reaches the data centre while the fibre is cut: ok
while cut: event=dc_sync state=failed not observed
rules removed in 0.2 s
fibre route confirmed: 10.77.30.10 via 10.77.20.2 dev eth0 src 10.77.20.10 uid 0 
    cache 
switched to fibre after 4.4 s: level=INFO event=uplink state=fibre successes=5
after removal: event=dc_link / event=dc_sync not observed
7: the hub is back on the fibre: ok
result: 0 checks failed
```
