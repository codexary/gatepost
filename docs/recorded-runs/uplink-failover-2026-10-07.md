# Uplink failover, 2026-10-07

- Run by: Noah Williams
- Commit: `9911eaf5e104ba28ad2cf3e1707b1a4fbce9e2fe` (`fix(lab): probe the data centre through the fibre instead of pinging the next hop`)
- Commands, from the repository root: `sh lab/uplink-failover.sh`
- Output: the output of `sh lab/uplink-failover.sh`.

Log lines omit the leading `time=` field.
日志省去行首的 `time=` 字段。

```text
kernel=Linux 7.0.14-linuxkit aarch64
readiness: ok
data-centre request addresses (address count):
10.77.30.2 2
curl: (7) Failed to connect to 10.77.30.10 port 8080 after 0 ms: Couldn't connect to server
staff-laptop HTTP refused (curl status 7): ok
1: the data centre has seen only the two exits: ok
cut interface: eth0
rules installed in 0.2 s
11: eth0@if51729: <BROADCAST,MULTICAST,UP,LOWER_UP> mtu 1500 qdisc noqueue state UP mode DEFAULT group default 
    link/ether 3a:11:8c:15:7e:fa brd ff:ff:ff:ff:ff:ff link-netnsid 0
10.77.30.0/24 dev eth0 proto kernel scope link src 10.77.30.2 
2: the cut looks like the incident; interface UP and connected route present: ok
PING 10.77.20.2 (10.77.20.2) 56(84) bytes of data.
64 bytes from 10.77.20.2: icmp_seq=1 ttl=64 time=0.044 ms

--- 10.77.20.2 ping statistics ---
1 packets transmitted, 1 received, 0% packet loss, time 0ms
rtt min/avg/max/mdev = 0.044/0.044/0.044/0.000 ms
3: the cut looks like the incident; primary next hop answers: ok
curl: (28) Connection timed out after 3002 milliseconds
4: the fibre path to the data centre is broken: ok
switched to 4G after 1.1 s: level=WARN event=uplink state=4g reason=dc_unreachable_via_fibre
backup route confirmed: 10.77.30.10 via 10.77.20.3 dev eth0 src 10.77.20.10 uid 0 
    cache 
5: the hub moves to the backup: ok
cut held for 76.1 s
data-centre requests from 10.77.30.3: start=0 end=6 during_cut=6
6: the hub still reaches the data centre while the fibre is cut: ok
while cut: event=dc_link state=failed not observed
while cut: event=dc_sync state=failed not observed
while cut: event=dc_link state=connected not observed
rules removed in 0.2 s
fibre route confirmed: 10.77.30.10 via 10.77.20.2 dev eth0 src 10.77.20.10 uid 0 
    cache 
switched to fibre after 1.1 s: level=INFO event=uplink state=fibre
after removal: event=dc_link / event=dc_sync not observed
7: the hub is back on the fibre: ok
result: 0 checks failed
```
