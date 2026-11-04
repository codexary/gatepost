# North entrance routes, 2026-10-27

- Run by: Yuki Tanaka
- Commit: `78895d01d5320eecf86965320e7b0ae96a666f83` (`fix(lab): let the venue router return fragmentation-needed to the hub`)
- Commands, from the repository root: `MTU=1400 sh lab/north-entrance.sh`, then `docker compose -f lab/compose.yaml exec hub ip route get 10.77.11.11`, then `docker compose -f lab/compose.yaml exec router tcpdump -n -r /tmp/north.pcap "icmp or greater 1400"`; with the router capture of the north-entrance drill running
- Output: First block: the hub's route to the north gate once it carried the learned MTU. Second block: the filtered capture.

The output lines are shown as printed.
输出各行照原样列出。

```text
10.77.11.11 via 10.77.20.2 dev eth0 src 10.77.20.10 uid 0 
    cache expires 599sec mtu 1400 
```

```text
reading from file /tmp/north.pcap, link-type LINUX_SLL2 (Linux cooked v2), snapshot length 262144
Warning: interface names might be incorrect
23:31:05.034779 eth2  Out IP 10.77.20.2 > 10.77.20.10: ICMP 10.77.11.12 unreachable - need to frag (mtu 1400), length 556
23:31:05.077990 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.39548: Flags [P.], seq 4053763748:4053770988, ack 315143855, win 517, options [nop,nop,TS val 1552510816 ecr 2867521894], length 7240
23:31:05.078001 eth2  Out IP 10.77.20.2 > 10.77.20.10: ICMP 10.77.11.11 unreachable - need to frag (mtu 1400), length 556
23:31:05.078010 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.39548: Flags [P.], seq 0:7240, ack 1, win 517, options [nop,nop,TS val 1552510816 ecr 2867521894], length 7240
23:31:05.078011 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.39548: Flags [P.], seq 0:7240, ack 1, win 517, options [nop,nop,TS val 1552510816 ecr 2867521894], length 7240
23:31:05.078030 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.39548: Flags [P.], seq 8214:16302, ack 1, win 517, options [nop,nop,TS val 1552510816 ecr 2867521895], length 8088
23:31:05.078030 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.39548: Flags [P.], seq 8214:16302, ack 1, win 517, options [nop,nop,TS val 1552510816 ecr 2867521895], length 8088
23:31:05.078048 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.39548: Flags [.], seq 16428:17776, ack 1, win 517, options [nop,nop,TS val 1552510816 ecr 2867521895], length 1348
23:31:05.078048 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.39548: Flags [.], seq 16428:17776, ack 1, win 517, options [nop,nop,TS val 1552510816 ecr 2867521895], length 1348
23:31:25.006891 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.51338: Flags [P.], seq 3985401241:3985408481, ack 1166567151, win 517, options [nop,nop,TS val 1857532439 ecr 1525806730], length 7240
23:31:25.006891 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.51338: Flags [P.], seq 0:7240, ack 1, win 517, options [nop,nop,TS val 1857532439 ecr 1525806730], length 7240
23:31:25.006904 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.51338: Flags [P.], seq 8214:15454, ack 1, win 517, options [nop,nop,TS val 1857532439 ecr 1525806730], length 7240
23:31:25.006904 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.51338: Flags [P.], seq 8214:15454, ack 1, win 517, options [nop,nop,TS val 1857532439 ecr 1525806730], length 7240
```
