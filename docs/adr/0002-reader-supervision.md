English | [简体中文](0002-reader-supervision.zh-CN.md)

# ADR 0002: Keep ticket state in the parent and supervise the scanner reader

- Status: Accepted
- Date: 2026-03-19
- Context: Gatepost gate reader supervision
- Decision makers: Ingrid Larsen, Mateo Rossi, Noah Williams

## Context

A scanner-reader can exit while the gate must keep making ticket decisions. The used flag for a ticket must survive a reader restart. The reader obtains newline-terminated scanner input. The parent owns `gate_store`, including used flags, and makes `ACCEPT` or `REJECT` decisions.

The team considered restarting all of `gated` with systemd after each reader failure. That is simpler but loses in-memory used flags. Restarting only the reader preserves them, at the cost of pipe framing, signal handling, and child state in the parent. The two layers address different failure scopes, so both are used.

## Decision

Run a reader as a child of `gated`. Create a pipe, `fork`, connect the child's standard output to the pipe, then `exec` the same binary with `--reader`. Send each completed scanner line as a two-byte length prefix followed by its bytes. The parent validates only complete records. A failed reader is restarted at most twice, after 100 ms and 200 ms. The parent handles SIGTERM, SIGHUP, and SIGCHLD through flags and a nonblocking self-pipe, doing reload and `waitpid(-1, ..., WNOHANG)` in the ordinary loop.

The reader also waits for scanner input and a stop signal through its own self-pipe, so a SIGTERM that arrives between a stop check and the next scanner wait ends that wait at once instead of after the 100 ms poll timeout. The parent uses an `O_CLOEXEC` status pipe to confirm that reader `exec` succeeded before sending `READY=1` to systemd. On failure the child writes `errno`; on success the write end closes automatically. This confirms that the reader started and `exec` succeeded. It does not confirm a hardware connection or a completed scan.

Use the systemd unit for the outer daemon lifecycle. Its `Restart=on-failure`, start limit, and watchdog apply to the full daemon. The build must include `libsystemd` for `Type=notify` to work.

## Consequences

Reader replacement preserves in-memory ticket state. A full daemon restart does not preserve it. The parent must frame pipe bytes, reap children, and bound restart attempts. The systemd unit has not been run under a real systemd PID 1 in the lab; the unit's operational effects remain to be checked on a device.

## Evidence

The Linux integration test covers duplicate rejection, SIGHUP reload, used-state preservation, reader SIGKILL and restart, SIGTERM with a partial line, timely exit of an idle reader on SIGTERM, and no `READY=1` after failed reader `exec`. With the reader held between its stop check and the scanner wait, SIGTERM ended it after 102.2–113.0 ms before the reader self-pipe and after 7.1–22.9 ms with it, for standard input, a terminal and a connected and an unreachable simulator. On Linux 7.0.14, aarch64, `./scripts/dev.sh test debug` passed all four tests: tickets, device, logging, and supervisor. The unsafe handler demonstration executed `printf` but did not demonstrate a deadlock.

## Code record

The [initial supervisor](https://github.com/codexary/gatepost/blob/aa59fcebfce213f33bfc0034752f386b8e52b269/gated/main.c) called `printf` from the signal handler; the [fix](https://github.com/codexary/gatepost/blob/b21f66a439caf7c78591a3be5b3e3d21aca9866a/gated/main.c) introduced the self-pipe. The [readiness fix](https://github.com/codexary/gatepost/blob/c140d33f51fa7722788f93646fe7db8a5c1b71b0/gated/main.c) added the exec status pipe. See [the code after the supervisor changes](https://github.com/codexary/gatepost/tree/478c07f901f29d96537621eb4e16c040f1687867).
