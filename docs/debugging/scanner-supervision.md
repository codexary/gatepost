English | [简体中文](scanner-supervision.zh-CN.md)

# Scanner supervision and signals

The first scanner supervisor called `printf` from its SIGCHLD handler. `printf` can acquire a stdio lock or allocate memory, neither of which is async-signal-safe; interruption while such state is held can deadlock or corrupt it. `scripts/unsafe-signal-handler.sh` compiles the first supervisor and shows the handler executing. Its output includes `signal 17 received`, and the source line containing `printf`. This demonstration confirms the unsafe path, not a deadlock on this run.

The fix uses a nonblocking self-pipe. Signal handlers only set `sig_atomic_t` flags and write one byte to the pipe. The ordinary `poll` loop does ticket reload and cleanup. SIGCHLD handling drains `waitpid(-1, ..., WNOHANG)` until no child remains; the loop records the reader's status so the later wait does not reap it twice. A self-pipe works with `poll` on Linux and other POSIX systems, while `signalfd` is Linux-specific. The reader is exec'd, so it has a fresh address space. The parent keeps the ticket store and serial validation state.

Run `./scripts/dev.sh test debug` for the integration test. It checks duplicate rejection, SIGHUP reload, preservation of used state, reader SIGKILL and restart, and SIGTERM. The reader emits complete length-prefixed records with one pipe write; the parent finishes such records before shutdown. A partial scanner line interrupted by termination has no decision.
