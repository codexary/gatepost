# Admission ThreadSanitizer check, 2026-04-16

- Run by: Ben Carter
- Commit: `e842b5eb48e4292e1272db21fde44388ce98cc46` (`test(gate-hub): reproduce double admission and TSan race`) for the first block; `d2fd55aa2d06b4d894a8352517930b033346cf16` (`fix(gate-hub): unify admission state and report lock failures`) for the second block
- Commands, from the repository root: `sh scripts/admission-tsan.sh`; in the build container, once on the defect commit and once on the fixed commit
- Output: First block: the defect run (exit status 66). Second block: the fixed run.

The output lines are shown as printed.
输出各行照原样列出。

```text
WARNING: ThreadSanitizer: data race (pid=176)
  Read of size 1 at 0xfffffffff780 by thread T2:
    #0 admission_scan /src/gate-hub/admission.c:11 (test_admission+0x118c)
  Previous write of size 1 at 0xfffffffff780 by thread T1:
    #0 admission_scan /src/gate-hub/admission.c:14 (test_admission+0x11b0)
SUMMARY: ThreadSanitizer: data race /src/gate-hub/admission.c:11 in admission_scan
```

```text
rounds=1000 mutex+1000 cas accepted=1 each
```
