# Hub threads in gdb, 2026-04-03

- Run by: Noah Williams
- Commit: `9d93dade39bd005902db086ec5b5ea4945b0a8b0` (`docs(quick-start): show observed decision and daemon log lines`)
- Commands, from the repository root: `sh scripts/hub-threads-gdb.sh`; in the build container (`./scripts/dev.sh shell`)
- Output: the output of `sh scripts/hub-threads-gdb.sh` (gdb attached to a running `gate-hub`); the output ends in the middle of thread 7.

The output lines are shown as printed.
输出各行照原样列出。

```text
0x0000ffffab66df58 in __libc_accept (fd=3, addr=..., len=0x0) at ../sysdeps/unix/sysv/linux/accept.c:26
26	../sysdeps/unix/sysv/linux/accept.c: No such file or directory.
  Id   Target Id                                  Frame 
* 1    Thread 0xffffab769f80 (LWP 265) "gate-hub" 0x0000ffffab66df58 in __libc_accept (fd=3, addr=..., len=0x0) at ../sysdeps/unix/sysv/linux/accept.c:26
  2    Thread 0xffffab57f1a0 (LWP 267) "gate-hub" 0x0000ffffab5fe834 in __futex_abstimed_wait_common64 (private=0, cancel=true, abstime=0x0, op=393, expected=0, futex_word=0xfffff08833f0) at ./nptl/futex-internal.c:57
  3    Thread 0xffffaad6f1a0 (LWP 268) "gate-hub" 0x0000ffffab5fe834 in __futex_abstimed_wait_common64 (private=0, cancel=true, abstime=0x0, op=393, expected=0, futex_word=0xfffff08833f0) at ./nptl/futex-internal.c:57
  4    Thread 0xffffaa55f1a0 (LWP 269) "gate-hub" 0x0000ffffab5fe834 in __futex_abstimed_wait_common64 (private=0, cancel=true, abstime=0x0, op=393, expected=0, futex_word=0xfffff08833f0) at ./nptl/futex-internal.c:57
  5    Thread 0xffffa9d4f1a0 (LWP 270) "gate-hub" 0x0000ffffab5fe834 in __futex_abstimed_wait_common64 (private=0, cancel=true, abstime=0x0, op=393, expected=0, futex_word=0xfffff08833f0) at ./nptl/futex-internal.c:57
  6    Thread 0xffffa953f1a0 (LWP 271) "gate-hub" 0x0000ffffab5fe834 in __futex_abstimed_wait_common64 (private=0, cancel=true, abstime=0x0, op=393, expected=0, futex_word=0xfffff08833f0) at ./nptl/futex-internal.c:57
  7    Thread 0xffffa8d2f1a0 (LWP 272) "gate-hub" 0x0000ffffab5fe834 in __futex_abstimed_wait_common64 (private=0, cancel=true, abstime=0x0, op=393, expected=0, futex_word=0xfffff08833f0) at ./nptl/futex-internal.c:57
  8    Thread 0xffffa851f1a0 (LWP 273) "gate-hub" 0x0000ffffab5fe834 in __futex_abstimed_wait_common64 (private=0, cancel=true, abstime=0x0, op=393, expected=0, futex_word=0xfffff08833f0) at ./nptl/futex-internal.c:57
  9    Thread 0xffffa7d0f1a0 (LWP 274) "gate-hub" 0x0000ffffab5fe834 in __futex_abstimed_wait_common64 (private=0, cancel=true, abstime=0x0, op=393, expected=0, futex_word=0xfffff08833f0) at ./nptl/futex-internal.c:57

Thread 9 (Thread 0xffffa7d0f1a0 (LWP 274) "gate-hub"):
#0  0x0000ffffab5fe834 in __futex_abstimed_wait_common64 (private=0, cancel=true, abstime=0x0, op=393, expected=0, futex_word=0xfffff08833f0) at ./nptl/futex-internal.c:57
#1  __futex_abstimed_wait_common (cancel=true, private=0, abstime=0x0, clockid=0, expected=0, futex_word=0xfffff08833f0) at ./nptl/futex-internal.c:87
#2  __GI___futex_abstimed_wait_cancelable64 (futex_word=futex_word@entry=0xfffff08833f0, expected=expected@entry=0, clockid=clockid@entry=0, abstime=abstime@entry=0x0, private=private@entry=0) at ./nptl/futex-internal.c:139
#3  0x0000ffffab601388 in __pthread_cond_wait_common (abstime=0x0, clockid=0, mutex=0xfffff0883398, cond=0xfffff08833c8) at ./nptl/pthread_cond_wait.c:503
#4  ___pthread_cond_wait (cond=0xfffff08833c8, mutex=0xfffff0883398) at ./nptl/pthread_cond_wait.c:618
#5  0x0000aaaae1c221c8 in queue_get (q=0xfffff0883280) at /src/gate-hub/main.c:194
#6  0x0000aaaae1c222a0 in pool_worker (argument=0xfffff0883268) at /src/gate-hub/main.c:212
#7  0x0000ffffab602030 in start_thread (arg=0x0) at ./nptl/pthread_create.c:442
#8  0x0000ffffab66bf1c in thread_start () at ../sysdeps/unix/sysv/linux/aarch64/clone.S:79

Thread 8 (Thread 0xffffa851f1a0 (LWP 273) "gate-hub"):
#0  0x0000ffffab5fe834 in __futex_abstimed_wait_common64 (private=0, cancel=true, abstime=0x0, op=393, expected=0, futex_word=0xfffff08833f0) at ./nptl/futex-internal.c:57
#1  __futex_abstimed_wait_common (cancel=true, private=0, abstime=0x0, clockid=0, expected=0, futex_word=0xfffff08833f0) at ./nptl/futex-internal.c:87
#2  __GI___futex_abstimed_wait_cancelable64 (futex_word=futex_word@entry=0xfffff08833f0, expected=expected@entry=0, clockid=clockid@entry=0, abstime=abstime@entry=0x0, private=private@entry=0) at ./nptl/futex-internal.c:139
#3  0x0000ffffab601388 in __pthread_cond_wait_common (abstime=0x0, clockid=0, mutex=0xfffff0883398, cond=0xfffff08833c8) at ./nptl/pthread_cond_wait.c:503
#4  ___pthread_cond_wait (cond=0xfffff08833c8, mutex=0xfffff0883398) at ./nptl/pthread_cond_wait.c:618
#5  0x0000aaaae1c221c8 in queue_get (q=0xfffff0883280) at /src/gate-hub/main.c:194
#6  0x0000aaaae1c222a0 in pool_worker (argument=0xfffff0883268) at /src/gate-hub/main.c:212
#7  0x0000ffffab602030 in start_thread (arg=0x0) at ./nptl/pthread_create.c:442
#8  0x0000ffffab66bf1c in thread_start () at ../sysdeps/unix/sysv/linux/aarch64/clone.S:79

Thread 7 (Thread 0xffffa8d2f1a0 (LWP 272) "gate-hub"):
#0  0x0000ffffab5fe834 in __futex_abstimed_wait_common64 (private=0, cancel=true, abstime=0x0, op=393, expected=0, futex_word=0xfffff08833f0) at ./nptl/futex-internal.c:57
#1  __futex_abstimed_wait_common (cancel=true, private=0, abstime=0x0, clockid=0, expected=0, futex_word=0xfffff08833f0) at ./nptl/futex-internal.c:87
#2  __GI___futex_abstimed_wait_cancelable64 (futex_word=futex_word@entry=0xfffff08833f0, expected=expected@entry=0, clockid=clockid@entry=0, abstime=abstime@entry=0x0, private=private@entry=0) at ./nptl/futex-internal.c:139
#3  0x0000ffffab601388 in __pthread_cond_wait_common (abstime=0x0, clockid=0, mutex=0xfffff0883398, cond=0xfffff08833c8) at ./nptl/pthread_cond_wait.c:503
```
