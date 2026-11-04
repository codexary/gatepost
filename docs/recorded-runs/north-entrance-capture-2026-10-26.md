# North entrance capture, 2026-10-26

- Run by: Noah Williams
- Commit: `1cb404241f50ebaf1c8765718bae5fe0434b0bab` (`test(lab): show north gates keep their old list behind a path-MTU black hole`)
- Commands, from the repository root: `MTU=1400 sh lab/north-entrance.sh`, then `MTU=1200 sh lab/north-entrance.sh`, then `docker compose -f lab/compose.yaml exec router timeout 150 tcpdump -U -n -i any -c 1000 -w /tmp/north.pcap "host 10.77.20.10 and ((host 10.77.11.11 and tcp port 8444) or icmp[icmptype] == icmp-unreach)"` with `MTU=1400 sh lab/north-entrance.sh` run again while it captures, then `docker compose -f lab/compose.yaml exec router tcpdump -n -r /tmp/north.pcap`
- Output: First block: the whole capture, as read back by the last command. Second block: the output of `MTU=1400 sh lab/north-entrance.sh` during that capture (exit status 1). Third block: the output of `MTU=1200 sh lab/north-entrance.sh` (exit status 1).

Docker Compose progress lines are left out.
省去 Docker Compose 的进度行。

```text
reading from file /tmp/north.pcap, link-type LINUX_SLL2 (Linux cooked v2), snapshot length 262144
Warning: interface names might be incorrect
04:04:17.003195 eth1  In  IP 10.77.11.11.40734 > 10.77.20.10.8444: Flags [S], seq 3231162722, win 64240, options [mss 1460,sackOK,TS val 2741571203 ecr 0,nop,wscale 7], length 0
04:04:17.003204 eth2  Out IP 10.77.11.11.40734 > 10.77.20.10.8444: Flags [S], seq 3231162722, win 64240, options [mss 1460,sackOK,TS val 2741571203 ecr 0,nop,wscale 7], length 0
04:04:17.003219 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.40734: Flags [S.], seq 162951038, ack 3231162723, win 65160, options [mss 1460,sackOK,TS val 220308207 ecr 2741571203,nop,wscale 7], length 0
04:04:17.003220 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.40734: Flags [S.], seq 162951038, ack 3231162723, win 65160, options [mss 1460,sackOK,TS val 220308207 ecr 2741571203,nop,wscale 7], length 0
04:04:17.003226 eth1  In  IP 10.77.11.11.40734 > 10.77.20.10.8444: Flags [.], ack 1, win 502, options [nop,nop,TS val 2741571203 ecr 220308207], length 0
04:04:17.003227 eth2  Out IP 10.77.11.11.40734 > 10.77.20.10.8444: Flags [.], ack 1, win 502, options [nop,nop,TS val 2741571203 ecr 220308207], length 0
04:04:17.003793 eth1  In  IP 10.77.11.11.40734 > 10.77.20.10.8444: Flags [P.], seq 1:518, ack 1, win 502, options [nop,nop,TS val 2741571204 ecr 220308207], length 517
04:04:17.003795 eth2  Out IP 10.77.11.11.40734 > 10.77.20.10.8444: Flags [P.], seq 1:518, ack 1, win 502, options [nop,nop,TS val 2741571204 ecr 220308207], length 517
04:04:17.003800 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.40734: Flags [.], ack 518, win 506, options [nop,nop,TS val 220308208 ecr 2741571204], length 0
04:04:17.003801 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.40734: Flags [.], ack 518, win 506, options [nop,nop,TS val 220308208 ecr 2741571204], length 0
04:04:17.003982 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.40734: Flags [P.], seq 1:1251, ack 518, win 506, options [nop,nop,TS val 220308208 ecr 2741571204], length 1250
04:04:17.003983 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.40734: Flags [P.], seq 1:1251, ack 518, win 506, options [nop,nop,TS val 220308208 ecr 2741571204], length 1250
04:04:17.003986 eth1  In  IP 10.77.11.11.40734 > 10.77.20.10.8444: Flags [.], ack 1251, win 524, options [nop,nop,TS val 2741571204 ecr 220308208], length 0
04:04:17.003986 eth2  Out IP 10.77.11.11.40734 > 10.77.20.10.8444: Flags [.], ack 1251, win 524, options [nop,nop,TS val 2741571204 ecr 220308208], length 0
04:04:17.004400 eth1  In  IP 10.77.11.11.40734 > 10.77.20.10.8444: Flags [P.], seq 518:1526, ack 1251, win 524, options [nop,nop,TS val 2741571205 ecr 220308208], length 1008
04:04:17.004401 eth2  Out IP 10.77.11.11.40734 > 10.77.20.10.8444: Flags [P.], seq 518:1526, ack 1251, win 524, options [nop,nop,TS val 2741571205 ecr 220308208], length 1008
04:04:17.004434 eth1  In  IP 10.77.11.11.40734 > 10.77.20.10.8444: Flags [P.], seq 1526:1695, ack 1251, win 524, options [nop,nop,TS val 2741571205 ecr 220308208], length 169
04:04:17.004435 eth2  Out IP 10.77.11.11.40734 > 10.77.20.10.8444: Flags [P.], seq 1526:1695, ack 1251, win 524, options [nop,nop,TS val 2741571205 ecr 220308208], length 169
04:04:17.004437 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.40734: Flags [.], ack 1695, win 516, options [nop,nop,TS val 220308209 ecr 2741571205], length 0
04:04:17.004437 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.40734: Flags [.], ack 1695, win 516, options [nop,nop,TS val 220308209 ecr 2741571205], length 0
04:04:17.004760 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.40734: Flags [P.], seq 1251:1591, ack 1695, win 517, options [nop,nop,TS val 220308209 ecr 2741571205], length 340
04:04:17.004762 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.40734: Flags [P.], seq 1251:1591, ack 1695, win 517, options [nop,nop,TS val 220308209 ecr 2741571205], length 340
04:04:17.004780 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.40734: Flags [P.], seq 1591:8831, ack 1695, win 517, options [nop,nop,TS val 220308209 ecr 2741571205], length 7240
04:04:17.004796 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.40734: Flags [P.], seq 8831:14623, ack 1695, win 517, options [nop,nop,TS val 220308209 ecr 2741571205], length 5792
04:04:17.008371 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.40734: Flags [.], seq 14623:16071, ack 1695, win 517, options [nop,nop,TS val 220308213 ecr 2741571205], length 1448
04:04:17.045699 eth1  In  IP 10.77.11.11.40734 > 10.77.20.10.8444: Flags [.], ack 1591, win 546, options [nop,nop,TS val 2741571246 ecr 220308209], length 0
04:04:17.045704 eth2  Out IP 10.77.11.11.40734 > 10.77.20.10.8444: Flags [.], ack 1591, win 546, options [nop,nop,TS val 2741571246 ecr 220308209], length 0
04:04:17.045715 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.40734: Flags [.], seq 16071:17519, ack 1695, win 517, options [nop,nop,TS val 220308250 ecr 2741571246], length 1448
04:04:17.221215 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.40734: Flags [.], seq 1591:3039, ack 1695, win 517, options [nop,nop,TS val 220308425 ecr 2741571246], length 1448
04:04:17.307487 eth1  In  IP 10.77.11.11.40734 > 10.77.20.10.8444: Flags [P.], seq 1695:1719, ack 1591, win 546, options [nop,nop,TS val 2741571508 ecr 220308209], length 24
04:04:17.307498 eth2  Out IP 10.77.11.11.40734 > 10.77.20.10.8444: Flags [P.], seq 1695:1719, ack 1591, win 546, options [nop,nop,TS val 2741571508 ecr 220308209], length 24
04:04:17.307532 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.40734: Flags [R], seq 162952629, win 0, length 0
04:04:17.307534 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.40734: Flags [R], seq 162952629, win 0, length 0
04:04:37.004027 eth1  In  IP 10.77.11.11.33596 > 10.77.20.10.8444: Flags [S], seq 727014528, win 64240, options [mss 1460,sackOK,TS val 1004348751 ecr 0,nop,wscale 7], length 0
04:04:37.004061 eth2  Out IP 10.77.11.11.33596 > 10.77.20.10.8444: Flags [S], seq 727014528, win 64240, options [mss 1460,sackOK,TS val 1004348751 ecr 0,nop,wscale 7], length 0
04:04:37.004118 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.33596: Flags [S.], seq 2292597242, ack 727014529, win 65160, options [mss 1460,sackOK,TS val 2046050059 ecr 1004348751,nop,wscale 7], length 0
04:04:37.004122 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.33596: Flags [S.], seq 2292597242, ack 727014529, win 65160, options [mss 1460,sackOK,TS val 2046050059 ecr 1004348751,nop,wscale 7], length 0
04:04:37.004144 eth1  In  IP 10.77.11.11.33596 > 10.77.20.10.8444: Flags [.], ack 1, win 502, options [nop,nop,TS val 1004348751 ecr 2046050059], length 0
04:04:37.004146 eth2  Out IP 10.77.11.11.33596 > 10.77.20.10.8444: Flags [.], ack 1, win 502, options [nop,nop,TS val 1004348751 ecr 2046050059], length 0
04:04:37.005435 eth1  In  IP 10.77.11.11.33596 > 10.77.20.10.8444: Flags [P.], seq 1:518, ack 1, win 502, options [nop,nop,TS val 1004348753 ecr 2046050059], length 517
04:04:37.005441 eth2  Out IP 10.77.11.11.33596 > 10.77.20.10.8444: Flags [P.], seq 1:518, ack 1, win 502, options [nop,nop,TS val 1004348753 ecr 2046050059], length 517
04:04:37.005466 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.33596: Flags [.], ack 518, win 506, options [nop,nop,TS val 2046050061 ecr 1004348753], length 0
04:04:37.005468 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.33596: Flags [.], ack 518, win 506, options [nop,nop,TS val 2046050061 ecr 1004348753], length 0
04:04:37.005912 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.33596: Flags [P.], seq 1:1251, ack 518, win 506, options [nop,nop,TS val 2046050061 ecr 1004348753], length 1250
04:04:37.005918 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.33596: Flags [P.], seq 1:1251, ack 518, win 506, options [nop,nop,TS val 2046050061 ecr 1004348753], length 1250
04:04:37.005938 eth1  In  IP 10.77.11.11.33596 > 10.77.20.10.8444: Flags [.], ack 1251, win 524, options [nop,nop,TS val 1004348753 ecr 2046050061], length 0
04:04:37.005940 eth2  Out IP 10.77.11.11.33596 > 10.77.20.10.8444: Flags [.], ack 1251, win 524, options [nop,nop,TS val 1004348753 ecr 2046050061], length 0
04:04:37.006812 eth1  In  IP 10.77.11.11.33596 > 10.77.20.10.8444: Flags [P.], seq 518:1526, ack 1251, win 524, options [nop,nop,TS val 1004348754 ecr 2046050061], length 1008
04:04:37.006816 eth2  Out IP 10.77.11.11.33596 > 10.77.20.10.8444: Flags [P.], seq 518:1526, ack 1251, win 524, options [nop,nop,TS val 1004348754 ecr 2046050061], length 1008
04:04:37.006903 eth1  In  IP 10.77.11.11.33596 > 10.77.20.10.8444: Flags [P.], seq 1526:1695, ack 1251, win 524, options [nop,nop,TS val 1004348754 ecr 2046050061], length 169
04:04:37.006905 eth2  Out IP 10.77.11.11.33596 > 10.77.20.10.8444: Flags [P.], seq 1526:1695, ack 1251, win 524, options [nop,nop,TS val 1004348754 ecr 2046050061], length 169
04:04:37.006911 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.33596: Flags [.], ack 1695, win 516, options [nop,nop,TS val 2046050062 ecr 1004348754], length 0
04:04:37.006913 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.33596: Flags [.], ack 1695, win 516, options [nop,nop,TS val 2046050062 ecr 1004348754], length 0
04:04:37.008045 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.33596: Flags [P.], seq 1251:1591, ack 1695, win 517, options [nop,nop,TS val 2046050063 ecr 1004348754], length 340
04:04:37.008052 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.33596: Flags [P.], seq 1251:1591, ack 1695, win 517, options [nop,nop,TS val 2046050063 ecr 1004348754], length 340
04:04:37.008094 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.33596: Flags [P.], seq 1591:8831, ack 1695, win 517, options [nop,nop,TS val 2046050063 ecr 1004348754], length 7240
04:04:37.008141 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.33596: Flags [P.], seq 8831:14623, ack 1695, win 517, options [nop,nop,TS val 2046050063 ecr 1004348754], length 5792
04:04:37.011349 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.33596: Flags [.], seq 14623:16071, ack 1695, win 517, options [nop,nop,TS val 2046050067 ecr 1004348754], length 1448
04:04:37.048677 eth1  In  IP 10.77.11.11.33596 > 10.77.20.10.8444: Flags [.], ack 1591, win 546, options [nop,nop,TS val 1004348796 ecr 2046050063], length 0
04:04:37.048693 eth2  Out IP 10.77.11.11.33596 > 10.77.20.10.8444: Flags [.], ack 1591, win 546, options [nop,nop,TS val 1004348796 ecr 2046050063], length 0
04:04:37.048713 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.33596: Flags [.], seq 16071:17519, ack 1695, win 517, options [nop,nop,TS val 2046050104 ecr 1004348796], length 1448
04:04:37.219891 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.33596: Flags [.], seq 1591:3039, ack 1695, win 517, options [nop,nop,TS val 2046050275 ecr 1004348796], length 1448
04:04:37.305136 eth1  In  IP 10.77.11.11.33596 > 10.77.20.10.8444: Flags [P.], seq 1695:1719, ack 1591, win 546, options [nop,nop,TS val 1004349052 ecr 2046050063], length 24
04:04:37.305144 eth2  Out IP 10.77.11.11.33596 > 10.77.20.10.8444: Flags [P.], seq 1695:1719, ack 1591, win 546, options [nop,nop,TS val 1004349052 ecr 2046050063], length 24
04:04:37.305170 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.33596: Flags [R], seq 2292598833, win 0, length 0
04:04:37.305173 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.33596: Flags [R], seq 2292598833, win 0, length 0
04:04:57.040395 eth1  In  IP 10.77.11.11.45788 > 10.77.20.10.8444: Flags [S], seq 3335296073, win 64240, options [mss 1460,sackOK,TS val 932707271 ecr 0,nop,wscale 7], length 0
04:04:57.040425 eth2  Out IP 10.77.11.11.45788 > 10.77.20.10.8444: Flags [S], seq 3335296073, win 64240, options [mss 1460,sackOK,TS val 932707271 ecr 0,nop,wscale 7], length 0
04:04:57.040445 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.45788: Flags [S.], seq 260816015, ack 3335296074, win 65160, options [mss 1460,sackOK,TS val 1932347859 ecr 932707271,nop,wscale 7], length 0
04:04:57.040446 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.45788: Flags [S.], seq 260816015, ack 3335296074, win 65160, options [mss 1460,sackOK,TS val 1932347859 ecr 932707271,nop,wscale 7], length 0
04:04:57.040459 eth1  In  IP 10.77.11.11.45788 > 10.77.20.10.8444: Flags [.], ack 1, win 502, options [nop,nop,TS val 932707272 ecr 1932347859], length 0
04:04:57.040460 eth2  Out IP 10.77.11.11.45788 > 10.77.20.10.8444: Flags [.], ack 1, win 502, options [nop,nop,TS val 932707272 ecr 1932347859], length 0
04:04:57.041319 eth1  In  IP 10.77.11.11.45788 > 10.77.20.10.8444: Flags [P.], seq 1:518, ack 1, win 502, options [nop,nop,TS val 932707273 ecr 1932347859], length 517
04:04:57.041321 eth2  Out IP 10.77.11.11.45788 > 10.77.20.10.8444: Flags [P.], seq 1:518, ack 1, win 502, options [nop,nop,TS val 932707273 ecr 1932347859], length 517
04:04:57.041328 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.45788: Flags [.], ack 518, win 506, options [nop,nop,TS val 1932347860 ecr 932707273], length 0
04:04:57.041329 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.45788: Flags [.], ack 518, win 506, options [nop,nop,TS val 1932347860 ecr 932707273], length 0
04:04:57.041516 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.45788: Flags [P.], seq 1:1251, ack 518, win 506, options [nop,nop,TS val 1932347860 ecr 932707273], length 1250
04:04:57.041517 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.45788: Flags [P.], seq 1:1251, ack 518, win 506, options [nop,nop,TS val 1932347860 ecr 932707273], length 1250
04:04:57.041520 eth1  In  IP 10.77.11.11.45788 > 10.77.20.10.8444: Flags [.], ack 1251, win 524, options [nop,nop,TS val 932707273 ecr 1932347860], length 0
04:04:57.041521 eth2  Out IP 10.77.11.11.45788 > 10.77.20.10.8444: Flags [.], ack 1251, win 524, options [nop,nop,TS val 932707273 ecr 1932347860], length 0
04:04:57.042083 eth1  In  IP 10.77.11.11.45788 > 10.77.20.10.8444: Flags [P.], seq 518:1526, ack 1251, win 524, options [nop,nop,TS val 932707273 ecr 1932347860], length 1008
04:04:57.042084 eth2  Out IP 10.77.11.11.45788 > 10.77.20.10.8444: Flags [P.], seq 518:1526, ack 1251, win 524, options [nop,nop,TS val 932707273 ecr 1932347860], length 1008
04:04:57.042133 eth1  In  IP 10.77.11.11.45788 > 10.77.20.10.8444: Flags [P.], seq 1526:1695, ack 1251, win 524, options [nop,nop,TS val 932707273 ecr 1932347860], length 169
04:04:57.042134 eth2  Out IP 10.77.11.11.45788 > 10.77.20.10.8444: Flags [P.], seq 1526:1695, ack 1251, win 524, options [nop,nop,TS val 932707273 ecr 1932347860], length 169
04:04:57.042138 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.45788: Flags [.], ack 1695, win 516, options [nop,nop,TS val 1932347860 ecr 932707273], length 0
04:04:57.042138 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.45788: Flags [.], ack 1695, win 516, options [nop,nop,TS val 1932347860 ecr 932707273], length 0
04:04:57.042687 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.45788: Flags [P.], seq 1251:1591, ack 1695, win 517, options [nop,nop,TS val 1932347861 ecr 932707273], length 340
04:04:57.042690 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.45788: Flags [P.], seq 1251:1591, ack 1695, win 517, options [nop,nop,TS val 1932347861 ecr 932707273], length 340
04:04:57.042717 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.45788: Flags [P.], seq 1591:8831, ack 1695, win 517, options [nop,nop,TS val 1932347861 ecr 932707273], length 7240
04:04:57.042742 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.45788: Flags [P.], seq 8831:14623, ack 1695, win 517, options [nop,nop,TS val 1932347861 ecr 932707273], length 5792
04:04:57.046541 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.45788: Flags [.], seq 14623:16071, ack 1695, win 517, options [nop,nop,TS val 1932347865 ecr 932707273], length 1448
04:04:57.085195 eth1  In  IP 10.77.11.11.45788 > 10.77.20.10.8444: Flags [.], ack 1591, win 546, options [nop,nop,TS val 932707316 ecr 1932347861], length 0
04:04:57.085201 eth2  Out IP 10.77.11.11.45788 > 10.77.20.10.8444: Flags [.], ack 1591, win 546, options [nop,nop,TS val 932707316 ecr 1932347861], length 0
04:04:57.085214 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.45788: Flags [.], seq 16071:17519, ack 1695, win 517, options [nop,nop,TS val 1932347903 ecr 932707316], length 1448
04:04:57.257575 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.45788: Flags [.], seq 1591:3039, ack 1695, win 517, options [nop,nop,TS val 1932348076 ecr 932707316], length 1448
04:04:57.340703 eth1  In  IP 10.77.11.11.45788 > 10.77.20.10.8444: Flags [P.], seq 1695:1719, ack 1591, win 546, options [nop,nop,TS val 932707572 ecr 1932347861], length 24
04:04:57.340715 eth2  Out IP 10.77.11.11.45788 > 10.77.20.10.8444: Flags [P.], seq 1695:1719, ack 1591, win 546, options [nop,nop,TS val 932707572 ecr 1932347861], length 24
04:04:57.340742 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.45788: Flags [R], seq 260817606, win 0, length 0
04:04:57.340744 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.45788: Flags [R], seq 260817606, win 0, length 0
04:05:17.048894 eth1  In  IP 10.77.11.11.48340 > 10.77.20.10.8444: Flags [S], seq 555180178, win 64240, options [mss 1460,sackOK,TS val 3428976013 ecr 0,nop,wscale 7], length 0
04:05:17.048898 eth2  Out IP 10.77.11.11.48340 > 10.77.20.10.8444: Flags [S], seq 555180178, win 64240, options [mss 1460,sackOK,TS val 3428976013 ecr 0,nop,wscale 7], length 0
04:05:17.048907 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.48340: Flags [S.], seq 1971607855, ack 555180179, win 65160, options [mss 1460,sackOK,TS val 2259887863 ecr 3428976013,nop,wscale 7], length 0
04:05:17.048908 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.48340: Flags [S.], seq 1971607855, ack 555180179, win 65160, options [mss 1460,sackOK,TS val 2259887863 ecr 3428976013,nop,wscale 7], length 0
04:05:17.048914 eth1  In  IP 10.77.11.11.48340 > 10.77.20.10.8444: Flags [.], ack 1, win 502, options [nop,nop,TS val 3428976013 ecr 2259887863], length 0
04:05:17.048914 eth2  Out IP 10.77.11.11.48340 > 10.77.20.10.8444: Flags [.], ack 1, win 502, options [nop,nop,TS val 3428976013 ecr 2259887863], length 0
04:05:17.049884 eth1  In  IP 10.77.11.11.48340 > 10.77.20.10.8444: Flags [P.], seq 1:518, ack 1, win 502, options [nop,nop,TS val 3428976014 ecr 2259887863], length 517
04:05:17.049893 eth2  Out IP 10.77.11.11.48340 > 10.77.20.10.8444: Flags [P.], seq 1:518, ack 1, win 502, options [nop,nop,TS val 3428976014 ecr 2259887863], length 517
04:05:17.049925 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.48340: Flags [.], ack 518, win 506, options [nop,nop,TS val 2259887864 ecr 3428976014], length 0
04:05:17.049928 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.48340: Flags [.], ack 518, win 506, options [nop,nop,TS val 2259887864 ecr 3428976014], length 0
04:05:17.050239 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.48340: Flags [P.], seq 1:1251, ack 518, win 506, options [nop,nop,TS val 2259887864 ecr 3428976014], length 1250
04:05:17.050244 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.48340: Flags [P.], seq 1:1251, ack 518, win 506, options [nop,nop,TS val 2259887864 ecr 3428976014], length 1250
04:05:17.050257 eth1  In  IP 10.77.11.11.48340 > 10.77.20.10.8444: Flags [.], ack 1251, win 524, options [nop,nop,TS val 3428976014 ecr 2259887864], length 0
04:05:17.050258 eth2  Out IP 10.77.11.11.48340 > 10.77.20.10.8444: Flags [.], ack 1251, win 524, options [nop,nop,TS val 3428976014 ecr 2259887864], length 0
04:05:17.050900 eth1  In  IP 10.77.11.11.48340 > 10.77.20.10.8444: Flags [P.], seq 518:1526, ack 1251, win 524, options [nop,nop,TS val 3428976015 ecr 2259887864], length 1008
04:05:17.050904 eth2  Out IP 10.77.11.11.48340 > 10.77.20.10.8444: Flags [P.], seq 518:1526, ack 1251, win 524, options [nop,nop,TS val 3428976015 ecr 2259887864], length 1008
04:05:17.050973 eth1  In  IP 10.77.11.11.48340 > 10.77.20.10.8444: Flags [P.], seq 1526:1695, ack 1251, win 524, options [nop,nop,TS val 3428976015 ecr 2259887864], length 169
04:05:17.050975 eth2  Out IP 10.77.11.11.48340 > 10.77.20.10.8444: Flags [P.], seq 1526:1695, ack 1251, win 524, options [nop,nop,TS val 3428976015 ecr 2259887864], length 169
04:05:17.050978 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.48340: Flags [.], ack 1695, win 516, options [nop,nop,TS val 2259887865 ecr 3428976015], length 0
04:05:17.050979 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.48340: Flags [.], ack 1695, win 516, options [nop,nop,TS val 2259887865 ecr 3428976015], length 0
04:05:17.051631 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.48340: Flags [P.], seq 1251:1591, ack 1695, win 517, options [nop,nop,TS val 2259887866 ecr 3428976015], length 340
04:05:17.051635 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.48340: Flags [P.], seq 1251:1591, ack 1695, win 517, options [nop,nop,TS val 2259887866 ecr 3428976015], length 340
04:05:17.051676 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.48340: Flags [P.], seq 1591:8831, ack 1695, win 517, options [nop,nop,TS val 2259887866 ecr 3428976015], length 7240
04:05:17.051704 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.48340: Flags [P.], seq 8831:14623, ack 1695, win 517, options [nop,nop,TS val 2259887866 ecr 3428976015], length 5792
04:05:17.056577 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.48340: Flags [.], seq 14623:16071, ack 1695, win 517, options [nop,nop,TS val 2259887871 ecr 3428976015], length 1448
04:05:17.097645 eth1  In  IP 10.77.11.11.48340 > 10.77.20.10.8444: Flags [.], ack 1591, win 546, options [nop,nop,TS val 3428976062 ecr 2259887866], length 0
04:05:17.097661 eth2  Out IP 10.77.11.11.48340 > 10.77.20.10.8444: Flags [.], ack 1591, win 546, options [nop,nop,TS val 3428976062 ecr 2259887866], length 0
04:05:17.097685 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.48340: Flags [.], seq 16071:17519, ack 1695, win 517, options [nop,nop,TS val 2259887912 ecr 3428976062], length 1448
04:05:17.265571 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.48340: Flags [.], seq 1591:3039, ack 1695, win 517, options [nop,nop,TS val 2259888080 ecr 3428976062], length 1448
04:05:17.349821 eth1  In  IP 10.77.11.11.48340 > 10.77.20.10.8444: Flags [P.], seq 1695:1719, ack 1591, win 546, options [nop,nop,TS val 3428976314 ecr 2259887866], length 24
04:05:17.349832 eth2  Out IP 10.77.11.11.48340 > 10.77.20.10.8444: Flags [P.], seq 1695:1719, ack 1591, win 546, options [nop,nop,TS val 3428976314 ecr 2259887866], length 24
04:05:17.349856 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.48340: Flags [R], seq 1971609446, win 0, length 0
04:05:17.349857 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.48340: Flags [R], seq 1971609446, win 0, length 0
04:05:37.019183 eth1  In  IP 10.77.11.11.59368 > 10.77.20.10.8444: Flags [S], seq 2926357796, win 64240, options [mss 1460,sackOK,TS val 3239492841 ecr 0,nop,wscale 7], length 0
04:05:37.019188 eth2  Out IP 10.77.11.11.59368 > 10.77.20.10.8444: Flags [S], seq 2926357796, win 64240, options [mss 1460,sackOK,TS val 3239492841 ecr 0,nop,wscale 7], length 0
04:05:37.019200 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.59368: Flags [S.], seq 2081632987, ack 2926357797, win 65160, options [mss 1460,sackOK,TS val 330717995 ecr 3239492841,nop,wscale 7], length 0
04:05:37.019202 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.59368: Flags [S.], seq 2081632987, ack 2926357797, win 65160, options [mss 1460,sackOK,TS val 330717995 ecr 3239492841,nop,wscale 7], length 0
04:05:37.019211 eth1  In  IP 10.77.11.11.59368 > 10.77.20.10.8444: Flags [.], ack 1, win 502, options [nop,nop,TS val 3239492841 ecr 330717995], length 0
04:05:37.019212 eth2  Out IP 10.77.11.11.59368 > 10.77.20.10.8444: Flags [.], ack 1, win 502, options [nop,nop,TS val 3239492841 ecr 330717995], length 0
04:05:37.020223 eth1  In  IP 10.77.11.11.59368 > 10.77.20.10.8444: Flags [P.], seq 1:518, ack 1, win 502, options [nop,nop,TS val 3239492842 ecr 330717995], length 517
04:05:37.020227 eth2  Out IP 10.77.11.11.59368 > 10.77.20.10.8444: Flags [P.], seq 1:518, ack 1, win 502, options [nop,nop,TS val 3239492842 ecr 330717995], length 517
04:05:37.020242 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.59368: Flags [.], ack 518, win 506, options [nop,nop,TS val 330717996 ecr 3239492842], length 0
04:05:37.020244 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.59368: Flags [.], ack 518, win 506, options [nop,nop,TS val 330717996 ecr 3239492842], length 0
04:05:37.020500 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.59368: Flags [P.], seq 1:1251, ack 518, win 506, options [nop,nop,TS val 330717997 ecr 3239492842], length 1250
04:05:37.020503 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.59368: Flags [P.], seq 1:1251, ack 518, win 506, options [nop,nop,TS val 330717997 ecr 3239492842], length 1250
04:05:37.020514 eth1  In  IP 10.77.11.11.59368 > 10.77.20.10.8444: Flags [.], ack 1251, win 524, options [nop,nop,TS val 3239492843 ecr 330717997], length 0
04:05:37.020515 eth2  Out IP 10.77.11.11.59368 > 10.77.20.10.8444: Flags [.], ack 1251, win 524, options [nop,nop,TS val 3239492843 ecr 330717997], length 0
04:05:37.021269 eth1  In  IP 10.77.11.11.59368 > 10.77.20.10.8444: Flags [P.], seq 518:1526, ack 1251, win 524, options [nop,nop,TS val 3239492843 ecr 330717997], length 1008
04:05:37.021271 eth2  Out IP 10.77.11.11.59368 > 10.77.20.10.8444: Flags [P.], seq 518:1526, ack 1251, win 524, options [nop,nop,TS val 3239492843 ecr 330717997], length 1008
04:05:37.021351 eth1  In  IP 10.77.11.11.59368 > 10.77.20.10.8444: Flags [P.], seq 1526:1695, ack 1251, win 524, options [nop,nop,TS val 3239492844 ecr 330717997], length 169
04:05:37.021353 eth2  Out IP 10.77.11.11.59368 > 10.77.20.10.8444: Flags [P.], seq 1526:1695, ack 1251, win 524, options [nop,nop,TS val 3239492844 ecr 330717997], length 169
04:05:37.021356 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.59368: Flags [.], ack 1695, win 516, options [nop,nop,TS val 330717998 ecr 3239492843], length 0
04:05:37.021358 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.59368: Flags [.], ack 1695, win 516, options [nop,nop,TS val 330717998 ecr 3239492843], length 0
04:05:37.022098 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.59368: Flags [P.], seq 1251:1591, ack 1695, win 517, options [nop,nop,TS val 330717998 ecr 3239492843], length 340
04:05:37.022104 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.59368: Flags [P.], seq 1251:1591, ack 1695, win 517, options [nop,nop,TS val 330717998 ecr 3239492843], length 340
04:05:37.022148 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.59368: Flags [P.], seq 1591:8831, ack 1695, win 517, options [nop,nop,TS val 330717998 ecr 3239492843], length 7240
04:05:37.022185 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.59368: Flags [P.], seq 8831:14623, ack 1695, win 517, options [nop,nop,TS val 330717998 ecr 3239492843], length 5792
04:05:37.025528 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.59368: Flags [.], seq 14623:16071, ack 1695, win 517, options [nop,nop,TS val 330718002 ecr 3239492843], length 1448
04:05:37.063437 eth1  In  IP 10.77.11.11.59368 > 10.77.20.10.8444: Flags [.], ack 1591, win 546, options [nop,nop,TS val 3239492886 ecr 330717998], length 0
04:05:37.063446 eth2  Out IP 10.77.11.11.59368 > 10.77.20.10.8444: Flags [.], ack 1591, win 546, options [nop,nop,TS val 3239492886 ecr 330717998], length 0
04:05:37.063462 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.59368: Flags [.], seq 16071:17519, ack 1695, win 517, options [nop,nop,TS val 330718040 ecr 3239492886], length 1448
04:05:37.234305 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.59368: Flags [.], seq 1591:3039, ack 1695, win 517, options [nop,nop,TS val 330718210 ecr 3239492886], length 1448
04:05:37.320472 eth1  In  IP 10.77.11.11.59368 > 10.77.20.10.8444: Flags [P.], seq 1695:1719, ack 1591, win 546, options [nop,nop,TS val 3239493143 ecr 330717998], length 24
04:05:37.320493 eth2  Out IP 10.77.11.11.59368 > 10.77.20.10.8444: Flags [P.], seq 1695:1719, ack 1591, win 546, options [nop,nop,TS val 3239493143 ecr 330717998], length 24
04:05:37.320541 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.59368: Flags [R], seq 2081634578, win 0, length 0
04:05:37.320545 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.59368: Flags [R], seq 2081634578, win 0, length 0
04:05:57.074696 eth1  In  IP 10.77.11.11.60722 > 10.77.20.10.8444: Flags [S], seq 450758935, win 64240, options [mss 1460,sackOK,TS val 3325513808 ecr 0,nop,wscale 7], length 0
04:05:57.074700 eth2  Out IP 10.77.11.11.60722 > 10.77.20.10.8444: Flags [S], seq 450758935, win 64240, options [mss 1460,sackOK,TS val 3325513808 ecr 0,nop,wscale 7], length 0
04:05:57.074708 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.60722: Flags [S.], seq 565258674, ack 450758936, win 65160, options [mss 1460,sackOK,TS val 3052657849 ecr 3325513808,nop,wscale 7], length 0
04:05:57.074710 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.60722: Flags [S.], seq 565258674, ack 450758936, win 65160, options [mss 1460,sackOK,TS val 3052657849 ecr 3325513808,nop,wscale 7], length 0
04:05:57.074715 eth1  In  IP 10.77.11.11.60722 > 10.77.20.10.8444: Flags [.], ack 1, win 502, options [nop,nop,TS val 3325513808 ecr 3052657849], length 0
04:05:57.074715 eth2  Out IP 10.77.11.11.60722 > 10.77.20.10.8444: Flags [.], ack 1, win 502, options [nop,nop,TS val 3325513808 ecr 3052657849], length 0
04:05:57.075240 eth1  In  IP 10.77.11.11.60722 > 10.77.20.10.8444: Flags [P.], seq 1:518, ack 1, win 502, options [nop,nop,TS val 3325513808 ecr 3052657849], length 517
04:05:57.075243 eth2  Out IP 10.77.11.11.60722 > 10.77.20.10.8444: Flags [P.], seq 1:518, ack 1, win 502, options [nop,nop,TS val 3325513808 ecr 3052657849], length 517
04:05:57.075251 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.60722: Flags [.], ack 518, win 506, options [nop,nop,TS val 3052657849 ecr 3325513808], length 0
04:05:57.075252 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.60722: Flags [.], ack 518, win 506, options [nop,nop,TS val 3052657849 ecr 3325513808], length 0
04:05:57.075419 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.60722: Flags [P.], seq 1:1251, ack 518, win 506, options [nop,nop,TS val 3052657850 ecr 3325513808], length 1250
04:05:57.075421 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.60722: Flags [P.], seq 1:1251, ack 518, win 506, options [nop,nop,TS val 3052657850 ecr 3325513808], length 1250
04:05:57.075428 eth1  In  IP 10.77.11.11.60722 > 10.77.20.10.8444: Flags [.], ack 1251, win 524, options [nop,nop,TS val 3325513809 ecr 3052657850], length 0
04:05:57.075428 eth2  Out IP 10.77.11.11.60722 > 10.77.20.10.8444: Flags [.], ack 1251, win 524, options [nop,nop,TS val 3325513809 ecr 3052657850], length 0
04:05:57.075795 eth1  In  IP 10.77.11.11.60722 > 10.77.20.10.8444: Flags [P.], seq 518:1526, ack 1251, win 524, options [nop,nop,TS val 3325513809 ecr 3052657850], length 1008
04:05:57.075797 eth2  Out IP 10.77.11.11.60722 > 10.77.20.10.8444: Flags [P.], seq 518:1526, ack 1251, win 524, options [nop,nop,TS val 3325513809 ecr 3052657850], length 1008
04:05:57.075834 eth1  In  IP 10.77.11.11.60722 > 10.77.20.10.8444: Flags [P.], seq 1526:1695, ack 1251, win 524, options [nop,nop,TS val 3325513809 ecr 3052657850], length 169
04:05:57.075835 eth2  Out IP 10.77.11.11.60722 > 10.77.20.10.8444: Flags [P.], seq 1526:1695, ack 1251, win 524, options [nop,nop,TS val 3325513809 ecr 3052657850], length 169
04:05:57.075837 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.60722: Flags [.], ack 1695, win 516, options [nop,nop,TS val 3052657850 ecr 3325513809], length 0
04:05:57.075837 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.60722: Flags [.], ack 1695, win 516, options [nop,nop,TS val 3052657850 ecr 3325513809], length 0
04:05:57.076137 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.60722: Flags [P.], seq 1251:1513, ack 1695, win 517, options [nop,nop,TS val 3052657850 ecr 3325513809], length 262
04:05:57.076139 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.60722: Flags [P.], seq 1251:1513, ack 1695, win 517, options [nop,nop,TS val 3052657850 ecr 3325513809], length 262
04:05:57.076153 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.60722: Flags [FP.], seq 1513:1537, ack 1695, win 517, options [nop,nop,TS val 3052657850 ecr 3325513809], length 24
04:05:57.076154 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.60722: Flags [FP.], seq 1513:1537, ack 1695, win 517, options [nop,nop,TS val 3052657850 ecr 3325513809], length 24
04:05:57.076181 eth1  In  IP 10.77.11.11.60722 > 10.77.20.10.8444: Flags [.], ack 1538, win 546, options [nop,nop,TS val 3325513809 ecr 3052657850], length 0
04:05:57.076183 eth2  Out IP 10.77.11.11.60722 > 10.77.20.10.8444: Flags [.], ack 1538, win 546, options [nop,nop,TS val 3325513809 ecr 3052657850], length 0
04:05:57.076192 eth1  In  IP 10.77.11.11.60722 > 10.77.20.10.8444: Flags [P.], seq 1695:1719, ack 1538, win 546, options [nop,nop,TS val 3325513809 ecr 3052657850], length 24
04:05:57.076193 eth2  Out IP 10.77.11.11.60722 > 10.77.20.10.8444: Flags [P.], seq 1695:1719, ack 1538, win 546, options [nop,nop,TS val 3325513809 ecr 3052657850], length 24
04:05:57.076197 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.60722: Flags [R], seq 565260212, win 0, length 0
04:05:57.076198 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.60722: Flags [R], seq 565260212, win 0, length 0
04:06:17.073622 eth1  In  IP 10.77.11.11.43640 > 10.77.20.10.8444: Flags [S], seq 102020560, win 64240, options [mss 1460,sackOK,TS val 1942586226 ecr 0,nop,wscale 7], length 0
04:06:17.073626 eth2  Out IP 10.77.11.11.43640 > 10.77.20.10.8444: Flags [S], seq 102020560, win 64240, options [mss 1460,sackOK,TS val 1942586226 ecr 0,nop,wscale 7], length 0
04:06:17.073636 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.43640: Flags [S.], seq 3718733284, ack 102020561, win 65160, options [mss 1460,sackOK,TS val 77674922 ecr 1942586226,nop,wscale 7], length 0
04:06:17.073637 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.43640: Flags [S.], seq 3718733284, ack 102020561, win 65160, options [mss 1460,sackOK,TS val 77674922 ecr 1942586226,nop,wscale 7], length 0
04:06:17.073645 eth1  In  IP 10.77.11.11.43640 > 10.77.20.10.8444: Flags [.], ack 1, win 502, options [nop,nop,TS val 1942586226 ecr 77674922], length 0
04:06:17.073646 eth2  Out IP 10.77.11.11.43640 > 10.77.20.10.8444: Flags [.], ack 1, win 502, options [nop,nop,TS val 1942586226 ecr 77674922], length 0
04:06:17.074612 eth1  In  IP 10.77.11.11.43640 > 10.77.20.10.8444: Flags [P.], seq 1:518, ack 1, win 502, options [nop,nop,TS val 1942586227 ecr 77674922], length 517
04:06:17.074616 eth2  Out IP 10.77.11.11.43640 > 10.77.20.10.8444: Flags [P.], seq 1:518, ack 1, win 502, options [nop,nop,TS val 1942586227 ecr 77674922], length 517
04:06:17.074630 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.43640: Flags [.], ack 518, win 506, options [nop,nop,TS val 77674923 ecr 1942586227], length 0
04:06:17.074631 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.43640: Flags [.], ack 518, win 506, options [nop,nop,TS val 77674923 ecr 1942586227], length 0
04:06:17.075119 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.43640: Flags [P.], seq 1:1251, ack 518, win 506, options [nop,nop,TS val 77674923 ecr 1942586227], length 1250
04:06:17.075123 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.43640: Flags [P.], seq 1:1251, ack 518, win 506, options [nop,nop,TS val 77674923 ecr 1942586227], length 1250
04:06:17.075133 eth1  In  IP 10.77.11.11.43640 > 10.77.20.10.8444: Flags [.], ack 1251, win 524, options [nop,nop,TS val 1942586227 ecr 77674923], length 0
04:06:17.075135 eth2  Out IP 10.77.11.11.43640 > 10.77.20.10.8444: Flags [.], ack 1251, win 524, options [nop,nop,TS val 1942586227 ecr 77674923], length 0
04:06:17.076008 eth1  In  IP 10.77.11.11.43640 > 10.77.20.10.8444: Flags [P.], seq 518:1526, ack 1251, win 524, options [nop,nop,TS val 1942586228 ecr 77674923], length 1008
04:06:17.076013 eth2  Out IP 10.77.11.11.43640 > 10.77.20.10.8444: Flags [P.], seq 518:1526, ack 1251, win 524, options [nop,nop,TS val 1942586228 ecr 77674923], length 1008
04:06:17.076083 eth1  In  IP 10.77.11.11.43640 > 10.77.20.10.8444: Flags [P.], seq 1526:1695, ack 1251, win 524, options [nop,nop,TS val 1942586228 ecr 77674923], length 169
04:06:17.076085 eth2  Out IP 10.77.11.11.43640 > 10.77.20.10.8444: Flags [P.], seq 1526:1695, ack 1251, win 524, options [nop,nop,TS val 1942586228 ecr 77674923], length 169
04:06:17.076090 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.43640: Flags [.], ack 1695, win 516, options [nop,nop,TS val 77674924 ecr 1942586228], length 0
04:06:17.076091 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.43640: Flags [.], ack 1695, win 516, options [nop,nop,TS val 77674924 ecr 1942586228], length 0
04:06:17.076768 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.43640: Flags [P.], seq 1251:1513, ack 1695, win 517, options [nop,nop,TS val 77674925 ecr 1942586228], length 262
04:06:17.076776 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.43640: Flags [P.], seq 1251:1513, ack 1695, win 517, options [nop,nop,TS val 77674925 ecr 1942586228], length 262
04:06:17.076821 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.43640: Flags [FP.], seq 1513:1537, ack 1695, win 517, options [nop,nop,TS val 77674925 ecr 1942586228], length 24
04:06:17.076822 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.43640: Flags [FP.], seq 1513:1537, ack 1695, win 517, options [nop,nop,TS val 77674925 ecr 1942586228], length 24
04:06:17.076929 eth1  In  IP 10.77.11.11.43640 > 10.77.20.10.8444: Flags [.], ack 1538, win 546, options [nop,nop,TS val 1942586229 ecr 77674925], length 0
04:06:17.076931 eth2  Out IP 10.77.11.11.43640 > 10.77.20.10.8444: Flags [.], ack 1538, win 546, options [nop,nop,TS val 1942586229 ecr 77674925], length 0
04:06:17.076955 eth1  In  IP 10.77.11.11.43640 > 10.77.20.10.8444: Flags [P.], seq 1695:1719, ack 1538, win 546, options [nop,nop,TS val 1942586229 ecr 77674925], length 24
04:06:17.076956 eth2  Out IP 10.77.11.11.43640 > 10.77.20.10.8444: Flags [P.], seq 1695:1719, ack 1538, win 546, options [nop,nop,TS val 1942586229 ecr 77674925], length 24
04:06:17.076968 eth2  In  IP 10.77.20.10.8444 > 10.77.11.11.43640: Flags [R], seq 3718734822, win 0, length 0
04:06:17.076970 eth1  Out IP 10.77.20.10.8444 > 10.77.11.11.43640: Flags [R], seq 3718734822, win 0, length 0
```

```text
fault: router eth1 mtu=1400
observation: router OUTPUT rules for ICMP
-A OUTPUT -p icmp -m icmp --icmp-type 3 -j DROP
precondition: hub is given a new list and restarted to load it before doors open
observation: /tickets counters after hub restart
gatepost_http_requests_total{route="tickets",status="200"} 0
gatepost_http_requests_total{route="tickets",status="206"} 0
gatepost_http_requests_total{route="tickets",status="304"} 0
gatepost_http_requests_total{route="tickets",status="400"} 0
gatepost_http_requests_total{route="tickets",status="403"} 0
gatepost_http_requests_total{route="tickets",status="404"} 0
gatepost_http_requests_total{route="tickets",status="405"} 0
gatepost_http_requests_total{route="tickets",status="416"} 0
gatepost_http_requests_total{route="tickets",status="503"} 0
gatepost_http_requests_total{route="tickets",status="500"} 0
scan: north1 ticket=GP-900000000001
scan: north1 ticket=GP-900000000001 result=REJECT reason=not_in_list
observation: at opening north1 scans GP-900000000001: REJECT not_in_list
scan: north1 ticket=GP-000000000001
scan: north1 ticket=GP-000000000001 result=ACCEPT reason=
north1 hub_link: online
scan: gate1 ticket=GP-900000000002
scan: gate1 ticket=GP-900000000002 result=ACCEPT reason=
scan: north1 ticket=GP-900000000003
scan: north1 ticket=GP-900000000003 result=REJECT reason=not_in_list
observation: north1 post-fault ticket_fetch lines (time removed)
level=WARN event=ticket_fetch state=failed http=200 curl=28 reason=timeout
observation: /tickets counters at end
gatepost_http_requests_total{route="tickets",status="200"} 12
gatepost_http_requests_total{route="tickets",status="206"} 0
gatepost_http_requests_total{route="tickets",status="304"} 8
gatepost_http_requests_total{route="tickets",status="400"} 0
gatepost_http_requests_total{route="tickets",status="403"} 0
gatepost_http_requests_total{route="tickets",status="404"} 0
gatepost_http_requests_total{route="tickets",status="405"} 0
gatepost_http_requests_total{route="tickets",status="416"} 0
gatepost_http_requests_total{route="tickets",status="503"} 0
gatepost_http_requests_total{route="tickets",status="500"} 0
result: north1 new list FAIL (not installed within 90 s; gate1 installed it)
result: north1 new ticket FAIL (GP-900000000003 not_in_list)
cleanup: router mtu 1500 ok
cleanup: router firewall unchanged ok
cleanup: original list ok
cleanup: gate1 online with original list ok
cleanup: gate2 online with original list ok
cleanup: north1 online with original list ok
cleanup: north2 online with original list ok
cleanup: hub route cache ok
```

```text
fault: router eth1 mtu=1200
observation: router OUTPUT rules for ICMP
-A OUTPUT -p icmp -m icmp --icmp-type 3 -j DROP
precondition: hub is given a new list and restarted to load it before doors open
observation: /tickets counters after hub restart
gatepost_http_requests_total{route="tickets",status="200"} 0
gatepost_http_requests_total{route="tickets",status="206"} 0
gatepost_http_requests_total{route="tickets",status="304"} 0
gatepost_http_requests_total{route="tickets",status="400"} 0
gatepost_http_requests_total{route="tickets",status="403"} 0
gatepost_http_requests_total{route="tickets",status="404"} 0
gatepost_http_requests_total{route="tickets",status="405"} 0
gatepost_http_requests_total{route="tickets",status="416"} 0
gatepost_http_requests_total{route="tickets",status="503"} 0
gatepost_http_requests_total{route="tickets",status="500"} 0
scan: north1 ticket=GP-900000000001
scan: north1 ticket=GP-900000000001 result=REJECT reason=not_in_list
observation: at opening north1 scans GP-900000000001: REJECT not_in_list
scan: north1 ticket=GP-000000000001
scan: north1 ticket=GP-000000000001 result=ACCEPT reason=
north1 hub_link: offline
observation: old ticket accepted offline: yes
scan: gate1 ticket=GP-900000000002
scan: gate1 ticket=GP-900000000002 result=ACCEPT reason=
scan: north1 ticket=GP-900000000003
scan: north1 ticket=GP-900000000003 result=REJECT reason=not_in_list
observation: north1 post-fault ticket_fetch lines (time removed)
level=WARN event=ticket_fetch state=failed http=0 curl=28 reason=timeout
observation: /tickets counters at end
gatepost_http_requests_total{route="tickets",status="200"} 2
gatepost_http_requests_total{route="tickets",status="206"} 0
gatepost_http_requests_total{route="tickets",status="304"} 7
gatepost_http_requests_total{route="tickets",status="400"} 0
gatepost_http_requests_total{route="tickets",status="403"} 0
gatepost_http_requests_total{route="tickets",status="404"} 0
gatepost_http_requests_total{route="tickets",status="405"} 0
gatepost_http_requests_total{route="tickets",status="416"} 0
gatepost_http_requests_total{route="tickets",status="503"} 0
gatepost_http_requests_total{route="tickets",status="500"} 0
result: north1 hub link FAIL (offline during old-ticket scan)
result: north1 new list FAIL (not installed within 90 s; gate1 installed it)
result: north1 new ticket FAIL (GP-900000000003 not_in_list)
cleanup: router mtu 1500 ok
cleanup: router firewall unchanged ok
cleanup: original list ok
cleanup: gate1 online with original list ok
cleanup: gate2 online with original list ok
cleanup: north1 online with original list ok
cleanup: north2 online with original list ok
cleanup: hub route cache ok
```
