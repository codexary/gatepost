# Status hold trace, 2026-10-30

- Run by: Noah Williams
- Commit: `ce780c5179d31ec39cc174fa7706692704bacd5a` (`test(lab): show a north gate behind a path-MTU black hole holds the TLS status port`)
- Commands, from the repository root: `sh lab/status-stall-blackhole.sh`, then `docker compose -f lab/compose.yaml exec --privileged hub sh -c 'timeout 70 strace -tt -T -e trace=accept,write,setsockopt,close -o /tmp/hub.strace $(for t in /proc/1/task/*; do printf " -p %s" ${t##*/}; done)'`, then `docker compose -f lab/compose.yaml exec hub grep -m1 EAGAIN /tmp/hub.strace`, then `docker compose -f lab/compose.yaml exec hub sh -c "grep '^27 ' /tmp/hub.strace | awk '/accept/ {n = 0} {line[++n] = \$0} /EAGAIN/ {for (i = 1; i <= n; i++) print line[i]; exit}'"`; in a fresh venue lab; the drill is left running while `strace` follows the hub
- Output: `strace` attach and detach lines, the first `EAGAIN`, the thread-27 lines from its last `accept` to that `EAGAIN`, and then the output of the drill that ran meanwhile (exit status 1).

The output lines are shown as printed.
输出各行照原样列出。

```text
strace: Process 1 attached
strace: Process 25 attached
strace: Process 26 attached
strace: Process 27 attached
strace: Process 28 attached
strace: Process 29 attached
strace: Process 30 attached
strace: Process 31 attached
strace: Process 32 attached
strace: Process 33 attached
strace: Process 34 attached
strace: Process 36 attached
strace: Process 38 attached
strace: Process 39 attached
strace: Process 1 detached
strace: Process 25 detached
strace: Process 26 detached
strace: Process 27 detached
strace: Process 28 detached
strace: Process 29 detached
strace: Process 30 detached
strace: Process 31 detached
strace: Process 32 detached
strace: Process 33 detached
strace: Process 34 detached
strace: Process 36 detached
strace: Process 38 detached
strace: Process 39 detached
27    18:31:17.209392 <... write resumed>) = -1 EAGAIN (Resource temporarily unavailable) <2.046789>
27    18:31:11.081384 <... accept resumed>{sa_family=AF_INET, sin_port=htons(39248), sin_addr=inet_addr("10.77.11.11")}, [16]) = 4 <0.072637>
27    18:31:11.081435 setsockopt(4, SOL_TCP, TCP_ULP, [7564404], 4) = -1 ENOENT (No such file or directory) <0.000910>
27    18:31:11.082393 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000030>
27    18:31:11.082458 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000024>
27    18:31:11.082565 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000036>
27    18:31:11.082638 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000025>
27    18:31:11.083008 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000028>
27    18:31:11.083081 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000035>
27    18:31:11.083154 write(4, "\26\3\3\0z\2\0\0v\3\3\217\333\214c\300z\242\275\35\315\243?X\237\216\330?\376\261kN"..., 1250) = 1250 <0.000057>
27    18:31:11.083271 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000025>
27    18:31:11.083325 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000027>
27    18:31:11.083727 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000026>
27    18:31:11.083790 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000026>
27    18:31:11.083898 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000025>
27    18:31:11.083963 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000022>
27    18:31:11.084057 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000031>
27    18:31:11.084119 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000027>
27    18:31:11.084472 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000025>
27    18:31:11.084523 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000026>
27    18:31:11.084642 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000031>
27    18:31:11.084710 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000026>
27    18:31:11.084876 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000029>
27    18:31:11.084942 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000024>
27    18:31:11.085052 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000030>
27    18:31:11.085112 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000026>
27    18:31:11.085236 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000029>
27    18:31:11.085303 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000026>
27    18:31:11.085360 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000026>
27    18:31:11.085428 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000026>
27    18:31:11.085534 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000027>
27    18:31:11.085590 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000025>
27    18:31:11.085694 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000026>
27    18:31:11.085749 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000021>
27    18:31:11.085803 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000021>
27    18:31:11.085854 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000025>
27    18:31:11.085906 write(4, "\27\3\3\1Q\306w\252#\363W\275\200\201g\270\351\370\367M&j~\310\302\2506\341\355\22\273w"..., 342) = 342 <0.000043>
27    18:31:11.085980 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000028>
27    18:31:11.086046 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000028>
27    18:31:11.086113 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000027>
27    18:31:11.086173 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000021>
27    18:31:11.086223 write(4, "\27\3\3 \21\332_h\222\334YeX$\2502\231\2418\0\330\357\30\16\337\306'\312\342\322\364f"..., 8214) = 8214 <0.000046>
27    18:31:11.086307 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000026>
27    18:31:11.086363 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000023>
27    18:31:11.086420 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000028>
27    18:31:11.086484 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000027>
27    18:31:11.086541 write(4, "\27\3\3 \21\353Z^\324\2577\228r)\36!\10n\277\364\35v\371\4*q\355\241H\355\6"..., 8214) = 8214 <0.000038>
27    18:31:11.086608 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000027>
27    18:31:11.086667 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000027>
27    18:31:11.086730 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000026>
27    18:31:11.086787 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000024>
27    18:31:11.086840 write(4, "\27\3\3 \0210v\322\321\3779nZ;\354#bo\255\257\25\347f\232\353f+h}#\344!"..., 8214) = 8214 <0.000028>
27    18:31:11.086899 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000019>
27    18:31:11.086950 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000022>
27    18:31:11.087021 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000018>
27    18:31:11.087069 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000019>
27    18:31:11.087118 write(4, "\27\3\3 \21x9_\2017\366\372\31\233\375\254@\254\216\335\27*\273\201Hgc9\243\351\310\312"..., 8214) = 8214 <0.000022>
27    18:31:11.087167 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000020>
27    18:31:11.087218 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000028>
27    18:31:11.087288 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000020>
27    18:31:11.087339 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000019>
27    18:31:11.087386 write(4, "\27\3\3 \21j\211\17\30\216\224\373RY\207\315\n\34-\34\377\233\7\365\3525\364c\334\212X\262"..., 8214) = 8214 <0.000025>
27    18:31:11.087443 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000020>
27    18:31:11.087490 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000019>
27    18:31:11.087542 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000019>
27    18:31:11.087589 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000019>
27    18:31:11.087635 write(4, "\27\3\3 \21Pw\\Aj\22\310\327\2400KK\32(\374\f\36\264]2\224\260\250\2e\351\34"..., 8214 <unfinished ...>
27    18:31:13.113864 <... write resumed>) = 5266 <2.026221>
27    18:31:13.113904 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000031>
27    18:31:13.113972 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000026>
27    18:31:13.114037 write(4, "\0101\24~Ps\345\3220\255\210U\221\3407\306.\n\264\1\340\37\r\310\220\235\21\203\247\210w\361"..., 2948) = 2948 <0.000026>
27    18:31:13.114108 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000027>
27    18:31:13.114175 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000027>
27    18:31:13.114252 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000025>
27    18:31:13.114306 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000027>
27    18:31:13.114374 write(4, "\27\3\3 \21\230\2}M\223OO{c\4<\264\312h\36?\277\313u\334\327\251\211\217\363\34\350"..., 8214 <unfinished ...>
27    18:31:15.162387 <... write resumed>) = 1396 <2.047999>
27    18:31:15.162445 setsockopt(4, SOL_SOCKET, SO_RCVTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000034>
27    18:31:15.162521 setsockopt(4, SOL_SOCKET, SO_SNDTIMEO_OLD, "\2\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 16) = 0 <0.000029>
27    18:31:15.162588 write(4, "^\25\362v\0\3109'\266r`~\223\273\320|\367_\\\256I\322.T~\351\312-\200\314\326r"..., 6818 <unfinished ...>
27    18:31:17.209392 <... write resumed>) = -1 EAGAIN (Resource temporarily unavailable) <2.046789>
fault: router eth3 mtu=1400, fragmentation-needed not sent
hub served list: 20003 tickets, 3489406 bytes
8444 status probes: 290, longest wait: 6.10 s
8444 status waited 6.10 s at 18:31:11
8444 status waited 6.01 s at 18:31:31
8444 status waited 6.02 s at 18:31:51
hub status_client lines since drill start (time= removed):
level=WARN event=status_client state=timeout peer=10.77.11.11 held_ms=6128
level=WARN event=status_client state=handshake_failed reason=protocol peer=10.77.10.12
level=WARN event=status_client state=handshake_failed reason=protocol peer=10.77.10.11
level=WARN event=status_client state=handshake_failed reason=protocol peer=10.77.11.12
level=WARN event=status_client state=timeout peer=10.77.11.11 held_ms=6109
level=WARN event=status_client state=handshake_failed reason=protocol peer=10.77.10.11
level=WARN event=status_client state=timeout peer=10.77.11.11 held_ms=6120
level=WARN event=status_client state=handshake_failed reason=protocol peer=10.77.10.11
gate1 ticket_fetch lines since drill start (time= removed):
level=WARN event=ticket_fetch state=failed http=0 curl=28 reason=timeout phase=tls received=0 expected=unknown
gate1 new list: not installed within 60 s
gate2 ticket_fetch lines since drill start (time= removed):
level=WARN event=ticket_fetch state=failed http=0 curl=28 reason=timeout phase=tls received=0 expected=unknown
gate2 new list: not installed within 60 s
8081 status: HTTP 200 in 0.000149 s
result: 8444 held for 6.10 s while a north gate's download was lost; gate1 waited behind it
cleanup: gate1 probe stopped ok
cleanup: router mtu 1500 ok
cleanup: fragmentation-needed rule restored ok
cleanup: router OUTPUT restored ok
cleanup: data centre extra tickets restored ok
cleanup: hub original list installed ok
 Container gatepost-venue-hub-1 Restarting 
 Container gatepost-venue-hub-1 Started 
cleanup: hub restarted and /status ready ok
cleanup: gate1 original list installed ok
cleanup: gate2 original list installed ok
cleanup: north1 original list installed ok
cleanup: north2 original list installed ok
cleanup: backup=lab/keys/generated/.status-stall-blackhole.i7fSM2
```
