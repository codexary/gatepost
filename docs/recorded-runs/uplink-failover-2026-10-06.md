# Uplink failover, 2026-10-06

- Run by: Noah Williams
- Commit: `ed5165f1843a131015bdb27c4972d3329163bb0c` (`test(lab): reproduce a cut beyond the primary router that the next-hop check misses`)
- Commands, from the repository root: `sh lab/uplink-failover.sh`
- Output: the output of `sh lab/uplink-failover.sh`.

Log lines omit the leading `time=` field.
日志省去行首的 `time=` 字段。

```text
kernel=Linux 7.0.14-linuxkit aarch64
readiness: ok
data-centre request addresses (address count):
10.77.30.2 2
1: the data centre has seen only the two exits: ok
cut interface: eth3
rules installed in 0.1 s
14: eth3@if51621: <BROADCAST,MULTICAST,UP,LOWER_UP> mtu 1500 qdisc noqueue state UP mode DEFAULT group default 
    link/ether d2:08:1a:41:6a:a6 brd ff:ff:ff:ff:ff:ff link-netnsid 0
10.77.30.0/24 dev eth3 proto kernel scope link src 10.77.30.2 
2: the cut looks like the incident; interface UP and connected route present: ok
PING 10.77.20.2 (10.77.20.2) 56(84) bytes of data.
64 bytes from 10.77.20.2: icmp_seq=1 ttl=64 time=0.049 ms

--- 10.77.20.2 ping statistics ---
1 packets transmitted, 1 received, 0% packet loss, time 0ms
rtt min/avg/max/mdev = 0.049/0.049/0.049/0.000 ms
3: the cut looks like the incident; primary next hop answers: ok
curl: (28) Connection timed out after 3001 milliseconds
4: the fibre path to the data centre is broken: ok
while cut after 3.3 s: level=WARN event=dc_link state=failed
no event=uplink state=4g line within 20 s of the cut
backup route confirmed within 20 s: 0
5: the hub moves to the backup: FAIL
while cut after 68.4 s: level=ERROR event=dc_sync state=failed
cut held for 75.6 s
data-centre requests from 10.77.30.3: start=0 end=0 during_cut=0
6: the hub still reaches the data centre while the fibre is cut: FAIL
while cut: event=dc_link state=connected not observed
rules removed in 0.2 s
fibre route confirmed: 10.77.30.10 via 10.77.20.2 dev eth0 src 10.77.20.10 uid 0 
    cache 
no event=uplink line after removal
after removal after 1.3 s: level=INFO event=dc_link state=connected address=10.77.30.10
after removal after 12.6 s: level=INFO event=dc_sync state=available
7: the hub is back on the fibre: ok
result: 2 checks failed
```
