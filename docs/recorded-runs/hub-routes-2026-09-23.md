# Hub routes, 2026-09-23

- Run by: Yuki Tanaka
- Commit: `777cfd67eef34378fe4ec9cdb42080eb64f4228b` (`feat(gated): log another device answering ARP for the gate's address`) for the first block; `60be90a1ac8da55622400a5881702ddf9fab6a9d` (`feat(lab): give gates reserved DHCP leases and add a guest segment`) for the second block
- Commands, from the repository root: `docker compose -f lab/compose.yaml exec hub ip route`, then `docker compose -f lab/compose.yaml logs --no-log-prefix hub | grep -v '^time='`; the first block before the reserved-lease change, the second after it (`ip route` only)
- Output: First block: the hub's routes and start lines before the change. Second block: the hub's routes after it.

The output lines are shown as printed.
输出各行照原样列出。

```text
default via 10.77.10.1 dev eth0 
10.77.10.0/24 dev eth0 proto kernel scope link src 10.77.10.10 
10.77.20.0/24 dev eth1 proto kernel scope link src 10.77.20.10 
10.77.30.0/24 via 10.77.20.2 dev eth1 
RTNETLINK answers: File exists
udp server port=7001 discovery=7002
listening=0.0.0.0:7000 mode=pool workers=8 queue=64
```

```text
default via 10.77.20.1 dev eth0 
10.77.10.0/24 via 10.77.20.2 dev eth0 
10.77.20.0/24 dev eth0 proto kernel scope link src 10.77.20.10 
10.77.30.0/24 via 10.77.20.2 dev eth0 
10.77.40.0/27 via 10.77.20.2 dev eth0 
```
