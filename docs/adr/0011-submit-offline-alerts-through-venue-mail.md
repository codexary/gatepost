English | [简体中文](0011-submit-offline-alerts-through-venue-mail.zh-CN.md)

# ADR 0011: Submit offline gate alerts through the venue mail service

- Status: Accepted
- Date: 2026-07-22
- Decision makers: Ingrid Larsen, Ben Carter, Noah Williams; Grace Kim consulted on the venue need; Fatima Zahra owns field validation

## Context

At the venue event on 2026-07-18, a side gate's network cable worked loose. The gate continued making offline scan decisions from its own ticket list and `used` marks. A ticket could therefore have been admitted at that gate and an online gate; whether any ticket was in fact admitted twice is not known. Fatima noticed only at close that the hub had stopped hearing from the gate. Grace asked on 2026-07-20 for the venue manager to receive an e-mail when a gate goes silent: staff cannot watch the hub log, and the manager already reads the venue mail service.

An SMTP server may accept a message while its final reply is lost. The hub must avoid losing the alert in that uncertain case and avoid sending a new alert merely because the hub restarted.

## Decision

Each gate sends `STATS <gate-id>` during its once-a-second link check. The id names a watch entry; it does not authenticate the device. Once a known gate has gone `alert_after_seconds` without a report, the hub submits one alert per incident through the venue mail service using libcurl and STARTTLS. Submission is refused if TLS cannot be established, and the server certificate is checked against the configured CA. `hub.conf` supplies `smtp_url`, `smtp_ca`, `smtp_from`, `smtp_to`, `state_file` and `alert_after_seconds`; `smtp_user` and `smtp_password_file` support an optional login, keeping the password in a separate file.

The hub saves `id seen incident sent` for each watched gate. It writes the incident to durable state before submission and marks `sent` in state only after a successful submission. The `Message-ID`, made from the gate id and incident time, stays the same on every retry of that incident. A new `STATS` clears the incident and sent mark, making a later silence a new incident.

## Options considered

- Let the gate send its own alert: a gate that has lost its network cannot send it.
- Put silent gates on a dashboard: someone must keep watching it.
- Submit through the venue mail service: the manager already reads that channel; chosen.

## Consequences

For an incident that remains silent while the hub and mail service operate, the hub follows an at-least-once submission strategy, with a stable `Message-ID` that a receiving system can use to drop a repeated copy. A new report clears even an alert that has not yet been submitted successfully, so that pending alert is no longer retried. It does not guarantee exactly once: SMTP acceptance and the hub's second state save are separate operations. A manager receives no recovery mail when a gate reports again; the next silence is a new incident. If the hub itself stops, it cannot alert anyone. A gate without a watch entry because it has never reported cannot be reported missing. Every `STATS` report rewrites and `fsync`s the state file; this decision makes no measured performance claim.

## Validation (added 2026-07-24)

The hub writes structured `event=mail_alert` and `event=mail_state` lines once per state transition. `test_mail_alert` uses a local SMTP server with STARTTLS, accepts the first message but drops its final reply, and checks that the retry has the same `Message-ID`; after `sent` is saved, a hub restart sends no third copy. The lab check stops gate1, observes one Mailpit message, restarts the hub while gate1 remains stopped, and still observes one message. This checks restart behavior after confirmed submission, not receiver deduplication or a manager reading the mail.
