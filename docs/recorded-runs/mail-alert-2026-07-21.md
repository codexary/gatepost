# Mail alert, 2026-07-21

- Run by: Noah Williams
- Commit: `434dfa2e61c519efd0395b84012a962a16a05460` (`fix(hub): persist mail alerts and configure STARTTLS submission`)
- Commands, from the repository root: `sh lab/mail-alert.sh`
- Output: the output of `sh lab/mail-alert.sh`.

Docker Compose progress lines are left out.
省去 Docker Compose 的进度行。

```text
alert sent gate=gate1 message-id=<gate-gate1-1784592021@hub.venue.lan>
Mailpit: one Gate gate1 offline alert
```

The SMTP exchange of the alert mail is kept as a packet capture in the repository, at commit `933e1879487e77f85bccb3fc6e6e57bb065b5110` (`docs(lab): record structured mail alert capture`). These commands read it; they are given as commands only, and their output is not reproduced here:

```sh
git show 933e1879487e77f85bccb3fc6e6e57bb065b5110:lab/captures/mail-alert/submission.pcap > /tmp/submission.pcap
tshark -r /tmp/submission.pcap -Y smtp -T fields -e frame.time_relative -e ip.src -e tcp.srcport -e ip.dst -e tcp.dstport -e smtp.response.code -e smtp.rsp.parameter -e smtp.req.command -e smtp.req.parameter
```
