English | [简体中文](2026-03-03-gate3-null-ticket.zh-CN.md)

# Gate 3 null-ticket crash — draft post-mortem

Status: Draft. The incident happened during entry to an evening event on Saturday 2026-02-28; the post-mortem meeting was held on 2026-03-03, the date in the file name. The duration and the number of affected scans still require venue records.

## Summary

Fatima Zahra reported that the `gated` daemon at Gate 3 crashed during an event and left a core file. In the historical defect, an unknown barcode made `gate_store_find` return `NULL`. `gate_store_use` then read `ticket->used` before checking that pointer. A Linux reproduction exited with status 139; gdb showed `ticket = 0x0` in `gate_store_use` at `libgate/tickets.c:50`.

## Impact

The affected process stopped handling further scans until restarted. In the simulator's Gate 3 crash scenario, Gate 3's scanner and outputs are offline while other gates continue admitting. This shows process isolation, not the venue's actual queue length. The available evidence does not establish the incident's duration, queue length, or number of affected scans. The laboratory input and ticket list contain synthetic barcodes; they are not venue customer data.

## Timeline

- Saturday 2026-02-28, during entry to the evening event: Fatima reported that Gate 3's process crashed and left a core file. The exact start and end of the outage are pending venue records.
- `a058409` introduced the ticket store and scan daemon with the null-pointer defect; its initial test covered first and repeated use of a known ticket.
- `682a11c` added a synthetic unknown-barcode crash reproduction.
- `b6f9178` added the regression expectation that an unknown barcode is rejected.
- `dbec320` changed `gate_store_use` to check `!ticket` before `ticket->used`.
- `ff5adc4` changed barcode copying to a bounded `memcpy` after length validation. This was a separate hardening change.
- `0736124` saved the Linux core inspection; `b7272e4` added the `stdin|tty|sim` scanner and `stdout|gpio|sim` output backends and simulator protocol.

## Root cause and trigger

The trigger was a barcode absent from the loaded ticket list. `gate_store_find` correctly returned `NULL`; its caller treated that result as a valid `gate_ticket *`. The fault was the dereference in `gate_store_use`. The prior test covered first use and repeated use of a known ticket but not an unknown ticket.

## Resolution

`gate_store_use` now returns `false` when `ticket` is `NULL` and reads `used` only when a ticket exists. The regression test asserts rejection of `GP-GATE3-UNKNOWN`. In the recorded fixed-path run, a known ticket returned `ACCEPT`, its repeat returned `REJECT`, and the unknown barcode returned `REJECT`. The current `gated` uses `gated/device.c` for scanner and output backends; `tests/test_device.py` covers standard I/O, a PTY scanner, and the simulator's two connections and output commands. It also confirms that stdin and PTY scanners accept CRLF, while simulator scan lines containing CR, NUL, or non-ASCII bytes are each rejected. GPIO still needs validation on hardware.

## What went well

The core and matching debug build made the failing frame and local pointer visible. The reproduction script reduced the event report to one synthetic input. A regression assertion protects the path that the original test missed.

## What went wrong

The caller did not honor the lookup function's `NULL` result. The initial test only exercised barcodes present in the store.

## Where we got lucky

The failing scan could be reproduced with synthetic data. No customer ticket data was needed for the test. Further claims about the event's consequences need venue records.

## Action items

- Mateo Rossi: check the null pointer in `gate_store_use`. Completed in `dbec320`.
- Noah Williams: keep the unknown-barcode assertion and add scan-boundary and device-protocol checks. Completed in `b6f9178` and `b7272e4`, respectively. Simulator scan-line validation was tested and fixed in `d81c94e` and `c491417`. Further ticket-file validation cases remain to be planned.
- Fatima Zahra and Grace Kim: reconcile the event timeline and affected scans from venue records before publishing impact figures. Pending.
