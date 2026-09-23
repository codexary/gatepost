English | [简体中文](udp-reliability.zh-CN.md)

# UDP reliability on the venue network

The measurement server runs on the hub at `10.77.20.10`; measurement datagrams reach it through the router. The measurement datagram is 24 bytes: `SCAN`, a network-order 32-bit sequence, and a 16-byte gate ID. The hub keeps a separate 32-packet receive window for each source address, port, and gate ID. It ignores oversized datagrams, duplicate sequence numbers, and datagrams outside the window. ACKs carry the highest contiguous sequence received. The sender retransmits outstanding datagrams after 200 ms and rejects an ACK beyond the highest sequence it has sent.

Run `sh lab/udp-window.sh` in the venue lab. It sends 100 datagrams with a 20 ms outbound delay and 0%, 5%, or 20% loss. Window 1 is stop-and-wait; window 8 permits eight in flight. The raw output and Linux kernel version are in `lab/captures/udp-reliability/netem.txt`. Each run is one random sample; compare the observed retransmissions and elapsed time rather than treating a single throughput number as a benchmark.

Production scan decisions and offline-admission reports use the framed TCP gate protocol. A gate appends each offline admission with a durable scan ID and calls `fsync` before opening its relay. When the hub returns, it uploads the record over TCP; the hub stores the scan ID once and reports same-ticket admissions at different gates in `/status`. UDP is used only for measuring how sequence numbers, ACKs, retransmission, and a window behave under loss.
