# Status stall, 2026-09-10

- Run by: Noah Williams
- Commit: `67ee07cc4f3d55cd62824159cfd9cb506fcad90c` (`test(gate-hub): expose status requests stuck behind a silent client`) for the first block; `1c16cff67b90066244ad0da9676566dd54cc2f66` (`docs(lab): record TCP keepalive window and congestion traces`) for the second block
- Commands, from the repository root: `WATCH=1200 sh lab/status-stall.sh`, then `sh lab/status-stall.sh`; the first on the defect commit with `lab/status-stall.sh` copied in from a later commit, the second on the fixed commit; the script generates a 200,000-ticket list in the hub first
- Output: First block: the 1200-second watch on the defect commit, with the hub send queue and the related log lines. Second block: the run on the fixed commit.

The output lines are shown as printed.
输出各行照原样列出。

```text
Linux 7.0.14-linuxkit aarch64
status before: HTTP 200 in 0.000131 s
gate2 download from port 45914 cut at 13:36:19
after 0 s: status HTTP 000 in 5.005774 s (no reply within 5 s)
after 10 s: status HTTP 000 in 5.000847 s (no reply within 5 s)
after 20 s: status HTTP 000 in 5.000404 s (no reply within 5 s)
after 30 s: status HTTP 000 in 4.999973 s (no reply within 5 s)
after 40 s: status HTTP 000 in 5.002524 s (no reply within 5 s)
after 50 s: status HTTP 000 in 5.002264 s (no reply within 5 s)
after 60 s: status HTTP 000 in 5.009656 s (no reply within 5 s)
after 70 s: status HTTP 000 in 5.000700 s (no reply within 5 s)
after 81 s: status HTTP 000 in 5.004641 s (no reply within 5 s)
after 91 s: status HTTP 000 in 5.007774 s (no reply within 5 s)
after 101 s: status HTTP 000 in 5.001004 s (no reply within 5 s)
after 111 s: status HTTP 000 in 5.001813 s (no reply within 5 s)
after 121 s: status HTTP 000 in 5.000719 s (no reply within 5 s)
after 131 s: status HTTP 000 in 5.009533 s (no reply within 5 s)
after 141 s: status HTTP 000 in 5.011632 s (no reply within 5 s)
after 151 s: status HTTP 000 in 5.008780 s (no reply within 5 s)
after 161 s: status HTTP 000 in 5.011144 s (no reply within 5 s)
after 172 s: status HTTP 000 in 5.001059 s (no reply within 5 s)
after 182 s: status HTTP 000 in 5.001034 s (no reply within 5 s)
after 192 s: status HTTP 000 in 5.006364 s (no reply within 5 s)
after 202 s: status HTTP 000 in 5.002099 s (no reply within 5 s)
after 212 s: status HTTP 000 in 5.004002 s (no reply within 5 s)
after 222 s: status HTTP 000 in 5.002939 s (no reply within 5 s)
after 232 s: status HTTP 000 in 5.010531 s (no reply within 5 s)
after 242 s: status HTTP 000 in 5.005547 s (no reply within 5 s)
after 252 s: status HTTP 000 in 5.002147 s (no reply within 5 s)
after 262 s: status HTTP 000 in 5.001870 s (no reply within 5 s)
after 273 s: status HTTP 000 in 5.006591 s (no reply within 5 s)
after 283 s: status HTTP 000 in 5.001962 s (no reply within 5 s)
after 293 s: status HTTP 000 in 5.001822 s (no reply within 5 s)
after 303 s: status HTTP 000 in 5.001658 s (no reply within 5 s)
after 313 s: status HTTP 000 in 5.003953 s (no reply within 5 s)
after 323 s: status HTTP 000 in 5.000055 s (no reply within 5 s)
after 333 s: status HTTP 000 in 5.008775 s (no reply within 5 s)
after 343 s: status HTTP 000 in 5.002588 s (no reply within 5 s)
after 353 s: status HTTP 000 in 5.009567 s (no reply within 5 s)
after 364 s: status HTTP 000 in 5.000255 s (no reply within 5 s)
after 374 s: status HTTP 000 in 5.011179 s (no reply within 5 s)
after 384 s: status HTTP 000 in 5.000647 s (no reply within 5 s)
after 394 s: status HTTP 000 in 5.007654 s (no reply within 5 s)
after 404 s: status HTTP 000 in 5.000254 s (no reply within 5 s)
after 414 s: status HTTP 000 in 5.000182 s (no reply within 5 s)
after 424 s: status HTTP 000 in 5.002596 s (no reply within 5 s)
after 434 s: status HTTP 000 in 5.001417 s (no reply within 5 s)
after 444 s: status HTTP 000 in 5.003880 s (no reply within 5 s)
after 454 s: status HTTP 000 in 5.001480 s (no reply within 5 s)
after 465 s: status HTTP 000 in 5.001489 s (no reply within 5 s)
after 475 s: status HTTP 000 in 5.011596 s (no reply within 5 s)
after 485 s: status HTTP 000 in 5.001694 s (no reply within 5 s)
after 495 s: status HTTP 000 in 5.001525 s (no reply within 5 s)
after 505 s: status HTTP 000 in 5.007760 s (no reply within 5 s)
after 515 s: status HTTP 000 in 5.006644 s (no reply within 5 s)
after 525 s: status HTTP 000 in 5.001122 s (no reply within 5 s)
after 535 s: status HTTP 000 in 5.011526 s (no reply within 5 s)
after 545 s: status HTTP 000 in 5.002552 s (no reply within 5 s)
after 556 s: status HTTP 000 in 5.002135 s (no reply within 5 s)
after 566 s: status HTTP 000 in 5.002658 s (no reply within 5 s)
after 576 s: status HTTP 000 in 5.011533 s (no reply within 5 s)
after 586 s: status HTTP 000 in 5.008265 s (no reply within 5 s)
after 596 s: status HTTP 000 in 5.001732 s (no reply within 5 s)
after 606 s: status HTTP 000 in 5.001169 s (no reply within 5 s)
after 616 s: status HTTP 000 in 5.001000 s (no reply within 5 s)
after 626 s: status HTTP 000 in 5.006409 s (no reply within 5 s)
after 636 s: status HTTP 000 in 5.003766 s (no reply within 5 s)
after 646 s: status HTTP 000 in 5.002405 s (no reply within 5 s)
after 657 s: status HTTP 000 in 5.005200 s (no reply within 5 s)
after 667 s: status HTTP 000 in 5.003235 s (no reply within 5 s)
after 677 s: status HTTP 000 in 5.002229 s (no reply within 5 s)
after 687 s: status HTTP 000 in 5.001358 s (no reply within 5 s)
after 697 s: status HTTP 000 in 5.001126 s (no reply within 5 s)
after 707 s: status HTTP 000 in 5.007249 s (no reply within 5 s)
after 717 s: status HTTP 000 in 5.000177 s (no reply within 5 s)
after 727 s: status HTTP 000 in 5.002119 s (no reply within 5 s)
after 737 s: status HTTP 000 in 5.001023 s (no reply within 5 s)
after 747 s: status HTTP 000 in 5.008425 s (no reply within 5 s)
after 758 s: status HTTP 000 in 5.001584 s (no reply within 5 s)
after 768 s: status HTTP 000 in 5.002794 s (no reply within 5 s)
after 778 s: status HTTP 000 in 5.003542 s (no reply within 5 s)
after 788 s: status HTTP 000 in 5.004675 s (no reply within 5 s)
after 798 s: status HTTP 000 in 5.008543 s (no reply within 5 s)
after 808 s: status HTTP 000 in 5.001118 s (no reply within 5 s)
after 818 s: status HTTP 000 in 5.000249 s (no reply within 5 s)
after 828 s: status HTTP 000 in 5.007753 s (no reply within 5 s)
after 838 s: status HTTP 000 in 5.006527 s (no reply within 5 s)
after 848 s: status HTTP 000 in 5.005009 s (no reply within 5 s)
after 859 s: status HTTP 000 in 5.002900 s (no reply within 5 s)
after 869 s: status HTTP 000 in 5.001983 s (no reply within 5 s)
after 879 s: status HTTP 000 in 5.002452 s (no reply within 5 s)
after 889 s: status HTTP 000 in 5.001498 s (no reply within 5 s)
after 899 s: status HTTP 000 in 5.004394 s (no reply within 5 s)
after 909 s: status HTTP 000 in 5.004367 s (no reply within 5 s)
after 919 s: status HTTP 000 in 5.010416 s (no reply within 5 s)
after 929 s: status HTTP 000 in 5.001484 s (no reply within 5 s)
after 939 s: status HTTP 000 in 5.004107 s (no reply within 5 s)
after 949 s: status HTTP 000 in 5.002302 s (no reply within 5 s)
after 960 s: status HTTP 200 in 0.000146 s
after 965 s: status HTTP 200 in 0.000163 s
after 970 s: status HTTP 200 in 0.000124 s
after 975 s: status HTTP 200 in 0.000140 s
after 980 s: status HTTP 200 in 0.000122 s
after 985 s: status HTTP 200 in 0.000136 s
after 990 s: status HTTP 200 in 0.000146 s
after 995 s: status HTTP 200 in 0.000121 s
after 1000 s: status HTTP 200 in 0.000140 s
after 1005 s: status HTTP 200 in 0.000202 s
after 1011 s: status HTTP 200 in 0.000141 s
after 1016 s: status HTTP 200 in 0.000139 s
after 1021 s: status HTTP 200 in 0.000150 s
after 1026 s: status HTTP 200 in 0.000146 s
after 1031 s: status HTTP 200 in 0.000132 s
after 1036 s: status HTTP 200 in 0.000125 s
after 1041 s: status HTTP 200 in 0.000159 s
after 1046 s: status HTTP 200 in 0.000141 s
after 1051 s: status HTTP 200 in 0.000134 s
after 1056 s: status HTTP 200 in 0.000135 s
after 1061 s: status HTTP 200 in 0.000121 s
after 1067 s: status HTTP 200 in 0.000142 s
after 1072 s: status HTTP 200 in 0.000256 s
after 1077 s: status HTTP 200 in 0.000122 s
after 1082 s: status HTTP 200 in 0.000142 s
after 1087 s: status HTTP 200 in 0.000176 s
after 1092 s: status HTTP 200 in 0.000162 s
after 1097 s: status HTTP 200 in 0.000140 s
after 1102 s: status HTTP 200 in 0.000170 s
after 1107 s: status HTTP 200 in 0.000174 s
after 1112 s: status HTTP 200 in 0.000152 s
after 1118 s: status HTTP 200 in 0.000214 s
after 1123 s: status HTTP 200 in 0.000138 s
after 1128 s: status HTTP 200 in 0.000256 s
after 1133 s: status HTTP 200 in 0.000123 s
after 1138 s: status HTTP 200 in 0.000160 s
after 1143 s: status HTTP 200 in 0.000131 s
after 1148 s: status HTTP 200 in 0.000158 s
after 1153 s: status HTTP 200 in 0.000137 s
after 1158 s: status HTTP 200 in 0.000124 s
after 1163 s: status HTTP 200 in 0.000136 s
after 1168 s: status HTTP 200 in 0.000138 s
after 1174 s: status HTTP 200 in 0.000132 s
after 1179 s: status HTTP 200 in 0.000141 s
after 1184 s: status HTTP 200 in 0.000151 s
after 1189 s: status HTTP 200 in 0.000169 s
after 1194 s: status HTTP 200 in 0.000131 s
after 1199 s: status HTTP 200 in 0.000127 s
## hub send queue towards gate2 (ss -tn on the hub)
Recv-Q Send-Q Local Address:Port Peer Address:PortProcess
## gate1 ticket_fetch log lines since the drill started (time= removed)
level=WARN event=ticket_fetch state=failed http=0 curl=28
level=INFO event=ticket_fetch state=recovered
## hub status_client log lines since the drill started (time= removed)
none
```

```text
Linux 7.0.14-linuxkit aarch64
status before: HTTP 200 in 0.000141 s
gate2 download from port 36522 cut at 13:57:05
after 0 s: status HTTP 200 in 3.852651 s
after 9 s: status HTTP 200 in 0.000140 s
after 14 s: status HTTP 200 in 0.000148 s
after 19 s: status HTTP 200 in 0.000160 s
after 24 s: status HTTP 200 in 0.000140 s
after 29 s: status HTTP 200 in 0.000148 s
## hub send queue towards gate2 (ss -tn on the hub)
Recv-Q Send-Q Local Address:Port Peer Address:PortProcess
## gate1 ticket_fetch log lines since the drill started (time= removed)
none
## hub status_client log lines since the drill started (time= removed)
level=WARN event=status_client state=timeout peer=10.77.10.12 held_ms=4153
```
