English | [简体中文](README.zh-CN.md)

# Gatepost

## What Gatepost is

Gatepost is Elsworne's venue entry system. `gated` runs on a Linux gate device, reads barcodes and drives its lights and turnstile. It can use a local synthetic ticket list when the venue is offline. The venue hub will coordinate gates and distribute ticket lists. `libgate` owns the local ticket store.

## Quick start

Install Docker. From the repository root, build the debug binaries and open the build container:

```sh
./scripts/dev.sh build debug
./scripts/dev.sh shell
```

Inside the container, make a synthetic ticket list and scan the same ticket twice:

```sh
python3 tools/gen_tickets.py 10 build/tickets.txt
printf 'GP-000000000000\nGP-000000000000\n' | build/debug/gated build/tickets.txt
```

The two answers are `ACCEPT` and `REJECT`. Exit the container with `exit`. To see a gate's lights and turnstile, use the team's separate `gatepost-sim` repository with the [simulator protocol](docs/device/simulator-protocol.md).

## Build and test

`./scripts/dev.sh test debug` runs the test suite in the pinned Linux build image. The `release`, `asan` and `tsan` presets are also available. The image includes gdb and strace for the investigations in `docs/`.

## How the parts fit

`gated` supervises a scanner reader process. The parent keeps the ticket store and used flags across reader restarts; a self-pipe wakes it for SIGCHLD, SIGHUP and SIGTERM. `READY=1` confirms the reader started and `exec` succeeded, not that hardware is connected. `lab/systemd/gated.service` adds restart limits, a watchdog and journal integration. `gated` reads one barcode per line from standard input by default. It writes one `ACCEPT` or `REJECT` answer per scan to standard output. A real scanner can use `--scanner tty:/dev/ttyACM0`; hardware outputs can use `--outputs gpio:/dev/gpiochip0`. GPIO offsets come from `GATEPOST_GPIO_GREEN`, `GATEPOST_GPIO_RED`, `GATEPOST_GPIO_RELAY` and `GATEPOST_GPIO_NET` (defaults 0–3). The GPIO backend is only compiled and type-checked in CI; device behaviour is verified with the simulator, not on a physical gate. `--scanner sim:HOST:PORT` and `--outputs sim:HOST:PORT` connect to the simulator. Set `--gate-id ID` to identify the gate. `GATEPOST_SCANNER`, `GATEPOST_OUTPUTS` and `GATEPOST_GATE_ID` are environment fallbacks.

## Operating it

Tickets in this repository are synthetic; generate them with `tools/gen_tickets.py`. On a device, choose the scanner and outputs at startup. Standard output carries decisions and standard error carries device errors. An optional scan log path records `barcode=... result=...` on a buffered, long-lived file descriptor. Use `scripts/scan-syscalls.sh` and `scripts/scan-latency.sh` in the build container to inspect system calls and latency; see the [measurements](docs/perf/scan-syscalls.md).

`lab/sigterm_latency.py` measures stop latency for each scanner backend: from SIGTERM to supervisor exit at random moments with an idle reader, and from just before gdb detaches to reader exit after queuing SIGTERM while the reader is stopped before `poll`. It needs gdb; open the build container with `./scripts/dev.sh shell`, then run `python3 lab/sigterm_latency.py build/debug/gated 50`.

## Documents

See [scanner supervision](docs/debugging/scanner-supervision.md). 
See the [simulator protocol](docs/device/simulator-protocol.md), [Gate 3 crash investigation](docs/debugging/gate3-crash.md) and [team](docs/team.md).
