English | [简体中文](udp-reliability.zh-CN.md)

# UDP scan reliability in the venue lab

The measurement server on the hub also answers `DISCOVER` on `10.77.10.255:7002` with `10.77.10.10`, but the measurement client sends to the address it is given, and gates do not use discovery: they reach the hub at their `--hub` address. Scan datagrams are eight bytes: ASCII `SCAN`, followed by a network-order 32-bit sequence. The hub replies `ACK!` plus the highest contiguous sequence received. It stores up to 32 out-of-order sequence numbers, drops duplicates, and advances its cumulative ACK when gaps close. The sender retransmits unacknowledged datagrams after 200 ms. Window 1 is stop-and-wait; window 8 permits eight in flight. A new UDP source port starts a new measurement session. The lab service handles one measurement session and keeps no gate identity or durable state; it measures loss and retransmission, not a production protocol.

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
