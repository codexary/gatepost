# Upgrade rehearsal, 2026-10-16

- Run by: Noah Williams
- Commit: `61fe4c579606a54bd0ebc2ef3c2df965f4a78b3b` (`docs(lab): refresh the venue network captures for the backup exit`) for the previous release; `f57cd2d3af4c08ac64dd2e5b62bfef2aea1c7ce1` (`docs(adr): record signed tickets and gate authentication`) for the upgraded code
- Commands, from the repository root: `./scripts/dev.sh build debug`; once on the previous release and once on the upgraded code; the rehearsal then runs the two builds of `gated` and `gate-hub` by hand against one gate journal: (A) the old gate admits two tickets while the hub is unreachable; (B) the new hub and new gate, with MAC keys, connect for 10 s; (C) the hub stops, the gate admits one ticket offline, the hub comes back for 10 s; (R1) a hub without keys runs while the gate uploads, then the keys go back on the hub. After each stage the gate journal and the hub reports file are printed
- Output: Stage headings, scan results, the matching hub and gate log lines, and the journal and reports file after each stage.

The output lines are shown as printed.
输出各行照原样列出。

```text
== A: old gate (升级前), hub unreachable: two offline admissions
scan 1: ACCEPT
scan 2: ACCEPT
--- after A
journal:
b7471afbca9376f395c1664f5838a522 gate1 GP-000000000001
d01a9d04662299d24e27e625ce0bbbd0 gate1 GP-000000000002
hub reports file:
(none)
== B: new hub and new gate (升级后) with MAC keys, connected for 10 s
   level=WARN event=report gate=gate1 ticket=GP-000000000001 result=ERROR reason=mac_missing decision_us=6
   level=WARN event=report gate=gate1 ticket=GP-000000000001 result=ERROR reason=mac_missing decision_us=3
   level=WARN event=report gate=gate1 ticket=GP-000000000001 result=ERROR reason=mac_missing decision_us=3
   level=WARN event=report gate=gate1 ticket=GP-000000000001 result=ERROR reason=mac_missing decision_us=4
   level=WARN event=report gate=gate1 ticket=GP-000000000001 result=ERROR reason=mac_missing decision_us=4
   level=WARN event=report gate=gate1 ticket=GP-000000000001 result=ERROR reason=mac_missing decision_us=8
   level=ERROR event=offline_upload state=failed reason=hub_refused offset=0
--- after B
journal:
b7471afbca9376f395c1664f5838a522 gate1 GP-000000000001
d01a9d04662299d24e27e625ce0bbbd0 gate1 GP-000000000002
hub reports file:
(none)
== C: hub stopped, one new offline admission, hub back for 10 s
scan 3: ACCEPT
   level=WARN event=report gate=gate1 ticket=GP-000000000001 result=ERROR reason=mac_missing decision_us=6
   level=WARN event=report gate=gate1 ticket=GP-000000000001 result=ERROR reason=mac_missing decision_us=3
   level=WARN event=report gate=gate1 ticket=GP-000000000001 result=ERROR reason=mac_missing decision_us=3
   level=WARN event=report gate=gate1 ticket=GP-000000000001 result=ERROR reason=mac_missing decision_us=4
   level=WARN event=report gate=gate1 ticket=GP-000000000001 result=ERROR reason=mac_missing decision_us=2
   level=WARN event=report gate=gate1 ticket=GP-000000000001 result=ERROR reason=mac_missing decision_us=3
   level=ERROR event=offline_upload state=failed reason=hub_refused offset=0
--- after C
journal:
b7471afbca9376f395c1664f5838a522 gate1 GP-000000000001
d01a9d04662299d24e27e625ce0bbbd0 gate1 GP-000000000002
87e458b97933c49ea7b9bd1095d2d0c5 gate1 GP-000000000003 17a6c97672d46e8ce1a06a83eb062caffb5e21f2781c8f5a6741e6e4d4e57c21
hub reports file:
(none)
online scan 4: ACCEPT
   level=INFO event=scan gate=gate1 ticket=GP-000000000004 result=ACCEPT decision_us=346
== R1: hub without keys while the gate uploads (gate keeps its keys), 6 s
   level=WARN event=report gate=gate1 ticket=GP-000000000003 result=ERROR reason=invalid_report decision_us=6
   level=WARN event=report gate=gate1 ticket=GP-000000000003 result=ERROR reason=invalid_report decision_us=2
   level=WARN event=report gate=gate1 ticket=GP-000000000003 result=ERROR reason=invalid_report decision_us=3
   level=WARN event=report gate=gate1 ticket=GP-000000000003 result=ERROR reason=invalid_report decision_us=2
   level=WARN event=report gate=gate1 ticket=GP-000000000003 result=ERROR reason=invalid_report decision_us=2
online scan 5 through a hub without keys: REJECT
   level=INFO event=scan gate=gate1 length=106 result=REJECT decision_us=6
--- after R1
journal:
b7471afbca9376f395c1664f5838a522 gate1 GP-000000000001
d01a9d04662299d24e27e625ce0bbbd0 gate1 GP-000000000002
87e458b97933c49ea7b9bd1095d2d0c5 gate1 GP-000000000003 17a6c97672d46e8ce1a06a83eb062caffb5e21f2781c8f5a6741e6e4d4e57c21
hub reports file:
b7471afbca9376f395c1664f5838a522 gate1 GP-000000000001
d01a9d04662299d24e27e625ce0bbbd0 gate1 GP-000000000002
--- after R1, keys back on the hub
journal:
b7471afbca9376f395c1664f5838a522 gate1 GP-000000000001
d01a9d04662299d24e27e625ce0bbbd0 gate1 GP-000000000002
87e458b97933c49ea7b9bd1095d2d0c5 gate1 GP-000000000003 17a6c97672d46e8ce1a06a83eb062caffb5e21f2781c8f5a6741e6e4d4e57c21
hub reports file:
b7471afbca9376f395c1664f5838a522 gate1 GP-000000000001
d01a9d04662299d24e27e625ce0bbbd0 gate1 GP-000000000002
87e458b97933c49ea7b9bd1095d2d0c5 gate1 GP-000000000003
== check: reports the hub holds for gate1 versus the gate journal
hub reports for gate1: 3; gate1 journal lines: 3
```
