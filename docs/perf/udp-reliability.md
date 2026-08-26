English | [简体中文](udp-reliability.zh-CN.md)

# UDP scan reliability in the venue lab

The gate broadcasts `DISCOVER` to `10.77.10.255:7002`; the hub replies `10.77.10.10`. The measurement datagram is 24 bytes: `SCAN`, a network-order 32-bit sequence, and a 16-byte gate ID. The hub keeps a separate 32-packet receive window for each source address, port, and gate ID. It ignores oversized datagrams, duplicate sequence numbers, and datagrams outside the window. ACKs (`ACK!` plus a sequence) carry the highest contiguous sequence received. The sender retransmits outstanding datagrams after 200 ms and rejects an ACK beyond the highest sequence it has sent. Window 1 is stop-and-wait; window 8 permits eight in flight. The lab service keeps no gate identity or durable state; it measures loss and retransmission, not a production protocol.

The following is from `lab/captures/udp-reliability/netem.txt`, LinuxKit `7.0.14-linuxkit` on arm64 Docker Desktop. Each run sends 100 reports. `tc netem` on gate1 `eth0` added 20 ms outbound delay and the stated random loss; each row is one run, so the results include randomness. Throughput is application reports acknowledged per second.

| Loss | Window | Delivered | Retransmissions | Elapsed ms | Reports/s |
|---:|---:|---:|---:|---:|---:|
| 0% | 1 | 100 | 0 | 2576 | 38.82 |
| 0% | 8 | 100 | 0 | 316 | 316.46 |
| 5% | 1 | 100 | 5 | 3677 | 27.20 |
| 5% | 8 | 100 | 34 | 1387 | 72.10 |
| 20% | 1 | 100 | 24 | 7542 | 13.26 |
| 20% | 8 | 100 | 73 | 2516 | 39.75 |

The window helps at all three losses, but cumulative ACK and retransmitting the whole outstanding range waste packets when a gap occurs. At 20% loss the window needed 73 retransmissions per 100 reports. We therefore move scan reports to the existing TCP gate protocol for production: it already supplies ordered, reliable transfer, flow and congestion control. UDP remains for local broadcast discovery and this loss measurement. A dedicated UDP scan channel would need persistent scan IDs, multiple concurrent gate sessions, authenticated datagrams, and congestion control before deployment.
