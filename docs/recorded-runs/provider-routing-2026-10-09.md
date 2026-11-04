# Provider routing lab, 2026-10-09

- Run by: Yuki Tanaka
- Commit: `6f6b186bfa80942876b526abff92c0cf84ac59b3` (`feat(lab): add a provider routing lab and check the paths both exits take to the data centre`)
- Commands, from the repository root: `docker compose -f lab/bgp.yaml up -d`, then `sh lab/bgp-paths.sh`, then `docker compose -f lab/bgp.yaml down -v`
- Output: the output of `sh lab/bgp-paths.sh`.

BGP output omits the `Last update:` lines.
BGP 输出省去 `Last update:` 行。

```text
kernel=Linux 7.0.14-linuxkit aarch64
fibre: show bgp summary

IPv4 Unicast Summary:
BGP router identifier 192.0.2.18, local AS number 64496 VRF default vrf-id 0
BGP table version 3
RIB entries 5, using 640 bytes of memory
Peers 2, using 33 KiB of memory

Neighbor        V         AS   MsgRcvd   MsgSent   TblVer  InQ OutQ  Up/Down State/PfxRcd   PfxSnt Desc
192.0.2.19      4      64497         9        12        3    0    0 00:00:02            1        2 N/A
192.0.2.43      4      64500         9        15        3    0    0 00:00:02            1        3 N/A

Total number of neighbors 2
mobile: show bgp summary

IPv4 Unicast Summary:
BGP router identifier 192.0.2.26, local AS number 64497 VRF default vrf-id 0
BGP table version 3
RIB entries 5, using 640 bytes of memory
Peers 2, using 33 KiB of memory

Neighbor        V         AS   MsgRcvd   MsgSent   TblVer  InQ OutQ  Up/Down State/PfxRcd   PfxSnt Desc
192.0.2.18      4      64496        12         9        3    0    0 00:00:02            2        1 N/A
192.0.2.27      4      64498        12        10        3    0    0 00:00:02            1        1 N/A

Total number of neighbors 2
transit: show bgp summary

IPv4 Unicast Summary:
BGP router identifier 192.0.2.34, local AS number 64498 VRF default vrf-id 0
BGP table version 2
RIB entries 3, using 384 bytes of memory
Peers 2, using 33 KiB of memory

Neighbor        V         AS   MsgRcvd   MsgSent   TblVer  InQ OutQ  Up/Down State/PfxRcd   PfxSnt Desc
192.0.2.26      4      64497        10        12        2    0    0 00:00:02            1        2 N/A
192.0.2.35      4      64500        10        12        2    0    0 00:00:02            1        2 N/A

Total number of neighbors 2
dc: show bgp summary

IPv4 Unicast Summary:
BGP router identifier 203.0.113.2, local AS number 64500 VRF default vrf-id 0
BGP table version 3
RIB entries 5, using 640 bytes of memory
Peers 2, using 33 KiB of memory

Neighbor        V         AS   MsgRcvd   MsgSent   TblVer  InQ OutQ  Up/Down State/PfxRcd   PfxSnt Desc
192.0.2.34      4      64498        12        11        3    0    0 00:00:02            1        1 N/A
192.0.2.42      4      64496        15        10        3    0    0 00:00:02            2        1 N/A

Total number of neighbors 2
summary command status: 0
1: every BGP session is Established: ok
fibre looking glass: 203.0.113.0/24
BGP routing table entry for 203.0.113.0/24, version 2
Paths: (1 available, best #1, table default)
  Advertised to non peer-group peers:
  192.0.2.19 192.0.2.43
  64500
    192.0.2.43 from 192.0.2.43 (203.0.113.2)
      Origin IGP, metric 0, localpref 200, valid, external, best (First path received)
mobile looking glass: 203.0.113.0/24
BGP routing table entry for 203.0.113.0/24, version 3
Paths: (2 available, best #1, table default)
  Not advertised to any peer
  64496 64500
    192.0.2.18 from 192.0.2.18 (192.0.2.18)
      Origin IGP, localpref 100, valid, external, best (Local Pref)
  64498 64500
    192.0.2.27 from 192.0.2.27 (192.0.2.34)
      Origin IGP, localpref 50, valid, external
2: fibre best AS_PATH is 64500: ok
3: mobile best is 64496 64500, with valid alternative 64498 64500: ok
both exits reach 203.0.113.0/24 through AS 64496: fibre="64500", mobile="64496 64500"
4: the two exits share the fibre operator backbone: ok
dc: show ip bgp 198.51.100.0/24
BGP routing table entry for 198.51.100.0/24, version 3
Paths: (1 available, best #1, table default)
  Not advertised to any peer
  64496
    192.0.2.42 from 192.0.2.42 (192.0.2.18)
      Origin IGP, metric 0, localpref 50, valid, external, best (First path received)
HTTP readiness: ok (curl status 0, HTTP 304)
fibre access interface remains UP: ok
venue-edge route: 203.0.113.10 via 192.0.2.11 dev eth1 src 192.0.2.10 uid 0 
    cache 
without SNAT: curl status 28, HTTP 000
cut fibre access towards 198.51.100.0/29: 4 packets dropped during request
reply goes back towards the venue fibre block through the cut access (AS_PATH "64496")
5: without SNAT the request times out through the cut fibre return path: ok
with SNAT: curl status 0, HTTP 304
API requests from 192.0.2.130: start=0 end=1 since_step_6=1
6: SNAT restores HTTP with source 192.0.2.130 while fibre access stays cut: ok
restored venue-edge defaults:
default via 192.0.2.3 dev eth2 metric 100 
default via 192.0.2.11 dev eth1 metric 400 
7: restore fibre access, both defaults and SNAT: ok
result: 0 checks failed
```
