# Certificate expiry check, 2026-10-23

- Run by: Ben Carter
- Commit: `f0c329a4ec0c3fdb698c75216b78542280b43a7a` (`feat(lab): refuse device certificates that are about to expire`)
- Commands, from the repository root: `sh lab/keys.sh`, then `sh lab/keys.sh --rotate`, then `sh lab/keys.sh`; with the hub leaf certificate replaced by one that expires in two days
- Output: The refusal of `sh lab/keys.sh` with the check that it exited with status 1 and left the files unchanged, then the output of `sh lab/keys.sh --rotate` and of the next `sh lab/keys.sh`.

The output lines are shown as printed.
输出各行照原样列出。

```text
lab/keys/generated/tls/hub/chain.pem: expires in 1 day
Device certificates expire within 7 days; stop the lab, run sh lab/keys.sh --rotate, then recreate its containers.
second keys.sh exit 1
files unchanged=yes
lab/keys/generated/signing-public.hex
lab/keys/generated/signing-secret.hex
lab/keys/generated/tickets-public.txt
lab/keys/generated/tickets.txt
lab/keys/generated/hub/gate1.hex
lab/keys/generated/gate/gate1.hex
lab/keys/generated/hub/gate2.hex
lab/keys/generated/gate/gate2.hex
lab/keys/generated/tls/offline/root.key
lab/keys/generated/tls/offline/root.crt
lab/keys/generated/tls/issuer/venue.key
lab/keys/generated/tls/issuer/venue.crt
lab/keys/generated/tls/hub/key.pem
lab/keys/generated/tls/hub/chain.pem
lab/keys/generated/tls/hub/ca.pem
lab/keys/generated/tls/gate1/key.pem
lab/keys/generated/tls/gate1/chain.pem
lab/keys/generated/tls/gate1/ca.pem
lab/keys/generated/tls/gate2/key.pem
lab/keys/generated/tls/gate2/chain.pem
lab/keys/generated/tls/gate2/ca.pem
lab/keys/generated/tls/dc/key.pem
lab/keys/generated/tls/dc/chain.pem
lab/keys/generated/tls/dc/ca.pem
lab/keys/generated/tls/dc2/key.pem
lab/keys/generated/tls/dc2/chain.pem
lab/keys/generated/tls/dc2/ca.pem
lab/keys/generated/signing-public.hex
lab/keys/generated/signing-secret.hex
lab/keys/generated/tickets-public.txt
lab/keys/generated/tickets.txt
lab/keys/generated/hub/gate1.hex
lab/keys/generated/gate/gate1.hex
lab/keys/generated/hub/gate2.hex
lab/keys/generated/gate/gate2.hex
lab/keys/generated/tls/offline/root.key
lab/keys/generated/tls/offline/root.crt
lab/keys/generated/tls/issuer/venue.key
lab/keys/generated/tls/issuer/venue.crt
lab/keys/generated/tls/hub/key.pem
lab/keys/generated/tls/hub/chain.pem
lab/keys/generated/tls/hub/ca.pem
lab/keys/generated/tls/gate1/key.pem
lab/keys/generated/tls/gate1/chain.pem
lab/keys/generated/tls/gate1/ca.pem
lab/keys/generated/tls/gate2/key.pem
lab/keys/generated/tls/gate2/chain.pem
lab/keys/generated/tls/gate2/ca.pem
lab/keys/generated/tls/dc/key.pem
lab/keys/generated/tls/dc/chain.pem
lab/keys/generated/tls/dc/ca.pem
lab/keys/generated/tls/dc2/key.pem
lab/keys/generated/tls/dc2/chain.pem
lab/keys/generated/tls/dc2/ca.pem
```
