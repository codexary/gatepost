English | [简体中文](tcp-connection.zh-CN.md)

# A TCP connection on a bad venue network

The raw captures in `lab/captures/tcp-network/` were recorded in an Ubuntu 24.04 virtual machine (Linux `6.8.0-151-generic`, aarch64) and include the kernel version. The download-cut drill in the first section ran on Docker Desktop (Linux `7.0.14-linuxkit`, aarch64) on an Apple silicon host.

## A gate that vanishes during a download

`lab/status-stall.sh` publishes a 200,000-ticket list on the hub and lets gate2 start downloading it with a 64 KiB receive buffer. Then it drops gate2's packets on that connection in both directions with `iptables`, as a power loss would. Every five seconds it asks the hub's `/status` from the hub itself; at the end it prints the hub's send queue and the `ticket_fetch` lines of gate1 and the `status_client` lines of the hub since the cut. The hub gives every status connection two seconds for each read or write and ten seconds in all (ADR 0015), so the listener answers again within about two seconds of the cut. `WATCH=<seconds>` sets how long the drill watches; the default is 30.

## Restart and TIME_WAIT

The hub sets `SO_REUSEADDR` before binding its listeners. The restart drill opens a connection, sends a malformed request, closes it, and immediately restarts the hub on the same port. It then repeats the restart twice on a plain listener of its own whose side closes the connection first, so that side stays in `TIME_WAIT`. With `SO_REUSEADDR` on neither listener, the new one cannot bind the port (`EADDRINUSE`); with it on both, it can. The old listener needs the option as well, because the connection left in `TIME_WAIT` keeps the setting of the listener that accepted it. The result is in `restart.txt`.

## Congested uplink

The `tc` token-bucket shaper on the venue router limits the data-centre path to 20 Mbit/s. The `cwnd.txt` capture records sender-side `ss -ti` samples during a ticket download. In this experiment the only congestion control algorithms enabled were `reno` and `cubic` (`tcp_available_congestion_control`). These are one-run observations of CUBIC under this shaper, not a performance comparison.
