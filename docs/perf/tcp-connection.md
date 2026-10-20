English | [简体中文](tcp-connection.zh-CN.md)

# A TCP connection on a bad venue network

The raw captures in `lab/captures/tcp-network/` were recorded in an Ubuntu 24.04 virtual machine (Linux `6.8.0-151-generic`, aarch64) and include the kernel version. The download-cut drill in the first section ran on Docker Desktop (Linux `7.0.14-linuxkit`, aarch64) on an Apple silicon host.

## A gate that vanishes during a download

`lab/status-stall.sh` publishes a 200,000-ticket list on the hub and lets gate2 start downloading it with a 64 KiB receive buffer. The download uses gate2's certificate over TLS on port 8444. Then it drops gate2's packets on that connection in both directions with `iptables`, as a power loss would. Every five seconds it asks `/status` on port 8081 from the hub itself and on port 8444 from gate1 with its certificate; at the end it prints the hub's send queue and the `ticket_fetch` lines of gate1 and the `status_client` lines of the hub since the cut. The hub cuts a status connection after two seconds without any byte of progress on a read or write, and after ten seconds in all (ADR 0015). The step restarts whenever the kernel takes a few more bytes after a wait, so in the lab the first `/status` on the stalled listener after the cut waited about 3.6–3.9 s, and the hub logged `held_ms` near 4200 for the whole connection, counted from accept (on 8081 before device TLS, on 8444 after it). `WATCH=<seconds>` sets how long the drill watches; the default is 30.

## Restart and TIME_WAIT

The hub sets `SO_REUSEADDR` before binding its listeners. The restart drill opens a connection, sends a malformed request, closes it, and immediately restarts the hub on the same port. It then repeats the restart twice on a plain listener of its own whose side closes the connection first, so that side stays in `TIME_WAIT`. With `SO_REUSEADDR` on neither listener, the new one cannot bind the port (`EADDRINUSE`); with it on both, it can. The old listener needs the option as well, because the connection left in `TIME_WAIT` keeps the setting of the listener that accepted it. The result is in `restart.txt`.

## A peer that disappears from an idle connection

`lab/tcp-keepalive.py` uses a listener of its own on the hub (port 7900), not the hub's listeners, which bound their connections with deadlines instead. It prints the kernel's keepalive defaults, sets `TCP_KEEPIDLE=2`, `TCP_KEEPINTVL=1` and `TCP_KEEPCNT=3` on the accepted socket, cuts gate1's side of the idle connection with `iptables`, and samples `ss -tio` on the hub every half second. `keepalive.txt` records the timer, the probe count and the time to close. The expected detection is about five seconds after the cut: two idle seconds followed by three probes one second apart. With the kernel defaults the first probe would come only after two hours. In the recorded run the probe counter in `ss` went from 1 to 3 between 2.3 and 4.5 seconds after the cut, and the hub's socket was closed 5.097 seconds after it, with `recv` failing as `Connection timed out`.

## A receiver that stops reading

`lab/tcp-zero-window.sh` connects two sockets of its own on the hub's loopback (port 7901): the receiver has a 4096-byte buffer and never reads, the sender keeps writing. `zero-window.pcap` and `zero-window.txt` capture and decode the advertised window reaching zero and the sender's window probes with `tshark` and `ss -tio`. TShark labels the repeated one-sequence-back packets “TCP Keep-Alive”; the sender's persist timer (in the capture the first probe follows the zero window by 0.21 s and the next ones come 0.42, 0.86 and 1.67 s apart, each gap twice the last) identifies them as window probes. The probes go on as long as the receiver answers them, so a peer that stays connected but never reads holds the sender until the application gives up. An exhausted receive window indicates receiver backpressure, not packet loss by itself.

## Congested uplink

The `tc` token-bucket shaper on the venue router limits the data-centre path to 20 Mbit/s. The `congestion.txt` capture records sender-side `ss -ti` samples of `cwnd` over time for separate completed Reno and CUBIC ticket downloads on the same 20 Mbit/s link. In this experiment the only congestion control algorithms enabled were `reno` and `cubic` (`tcp_available_congestion_control`), so the lab compares those two. Each transfer records its HTTP status, byte count, elapsed time, kernel, machine, and UTC timestamps. In the recorded run both downloads completed with HTTP 200 and 64,000,032 bytes, Reno in 36.1 s and CUBIC in 27.9 s. Reno slowed down while recovering from loss at the start. The difference in one download does not show which algorithm is faster on every network. CUBIC's samples rose steadily from 202 to 638 segments.
