#!/bin/sh
# Test-only keys for the lab; real tickets are signed by the data centre.
set -eu
export LC_ALL=C
umask 077
cd "$(dirname "$0")/.."
rotate=0
case "$#:$*" in
  0:) ;;
  1:--rotate) rotate=1 ;;
  *) printf 'usage: sh lab/keys.sh [--rotate]\n' >&2; exit 2 ;;
esac
mkdir -p lab/keys/generated
chmod 700 lab/keys/generated
mkdir -p lab/dc-runtime
if [ ! -e lab/dc-runtime/season-extra.txt ]; then
  : > lab/dc-runtime/season-extra.txt
fi
# Use the build image's compiler and libsodium, with a disposable build directory.
# Only the generated directory is writable; no host compiler or build cache is used.
docker run --rm -i --user "$(id -u):$(id -g)" \
  -v "$PWD:/src:ro" -v "$PWD/lab/keys/generated:/keys" \
  -w /src gatepost-build:current sh -s -- "$rotate" <<'SH'
set -eu
export LC_ALL=C
umask 077
pending=$(mktemp -d /keys/.prepare.XXXXXX)
trap 'rm -r "$pending"' 0
trap 'exit 1' HUP INT TERM
# Check complete sets before preparing any replacement credentials.
tls_files='offline/root.key offline/root.crt issuer/venue.key issuer/venue.crt'
for service in hub gate1 gate2 dc dc2 north1 north2; do
  tls_files="$tls_files $service/key.pem $service/chain.pem $service/ca.pem"
done
tls_present=0
tls_complete=1
for file in $tls_files; do
  if [ -e "/keys/tls/$file" ] || [ -L "/keys/tls/$file" ]; then
    tls_present=1
  fi
  if [ ! -f "/keys/tls/$file" ] || [ ! -s "/keys/tls/$file" ]; then
    tls_complete=0
  fi
done
if [ "$1" -ne 1 ]; then
  if [ "$tls_present" -eq 1 ] && [ "$tls_complete" -ne 1 ]; then
    printf 'Incomplete device certificate set in lab/keys/generated/tls/; restore it or use --rotate.\n' >&2
    exit 1
  fi
  if [ "$tls_present" -eq 1 ]; then
    . /src/lab/cert-expiry.sh
    if ! check_device_certificates /keys/tls lab/keys/generated/tls >&2; then
      printf 'Device certificates expire within 7 days; stop the lab, run sh lab/keys.sh --rotate, then recreate its containers.\n' >&2
      exit 1
    fi
  fi
  if { [ -e /keys/signing-public.hex ] || [ -e /keys/signing-secret.hex ]; } &&
      { [ ! -s /keys/signing-public.hex ] || [ ! -s /keys/signing-secret.hex ]; }; then
    printf 'Incomplete signing key pair in lab/keys/generated/; restore it or use --rotate.\n' >&2
    exit 1
  fi
fi
if [ "$1" -eq 1 ] || [ "$tls_present" -eq 0 ]; then
  sh /src/lab/device-certs.sh "$pending/tls" >/dev/null
fi
if ! cmake -S /src -B /tmp/ticket-sign-build -G Ninja -DCMAKE_BUILD_TYPE=Debug \
    > "$pending/build.log" 2>&1 ||
    ! cmake --build /tmp/ticket-sign-build --target ticket_sign >> "$pending/build.log" 2>&1; then
  cp "$pending/build.log" /keys/build.log
  printf 'lab/keys/generated/build.log\n' >&2
  exit 1
fi
signer=/tmp/ticket-sign-build/ticket_sign
if [ "$1" -eq 1 ] || { [ ! -e /keys/signing-public.hex ] && [ ! -e /keys/signing-secret.hex ]; }; then
  "$signer" keygen "$pending/signing-public.hex" "$pending/signing-secret.hex"
  chmod 600 "$pending/signing-public.hex" "$pending/signing-secret.hex"
else
  # A partial pair must not silently change the issuer of existing tickets.
  test -s /keys/signing-public.hex
  test -s /keys/signing-secret.hex
  chmod 600 /keys/signing-public.hex /keys/signing-secret.hex
fi
mkdir -p /keys/hub /keys/gate "$pending/hub" "$pending/gate"
chmod 700 /keys/hub /keys/gate
for gate in gate1 gate2 north1 north2; do
  hub_key=/keys/hub/$gate.hex
  gate_key=/keys/gate/$gate.hex
  if [ "$1" -eq 1 ] || { [ ! -e "$hub_key" ] && [ ! -e "$gate_key" ]; }; then
    openssl rand -hex 32 > "$pending/hub/$gate.hex"
    cp "$pending/hub/$gate.hex" "$pending/gate/$gate.hex"
  elif [ ! -e "$hub_key" ]; then
    cp "$gate_key" "$pending/hub/$gate.hex"
  elif [ ! -e "$gate_key" ]; then
    cp "$hub_key" "$pending/gate/$gate.hex"
  else
    cmp -s "$hub_key" "$gate_key"
  fi
  for role in hub gate; do
    key=/keys/$role/$gate.hex
    if [ -f "$pending/$role/$gate.hex" ]; then key=$pending/$role/$gate.hex; fi
    test "$(wc -c < "$key")" -eq 65
    LC_ALL=C awk 'NR != 1 || length($0) != 64 || $0 ~ /[^0-9a-fA-F]/ { exit 1 }
                 END { if (NR != 1) exit 1 }' "$key"
    chmod 600 "$key"
  done
done
key_dir=/keys
if [ -f "$pending/signing-secret.hex" ]; then key_dir=$pending; fi
{ printf 'season1:'; cat "$key_dir/signing-public.hex"; } > "$pending/tickets-public.txt"
# Match lab/Dockerfile: tickets 0 through 99, retaining their original ticket ids.
python3 /src/tools/gen_tickets.py 100 "$pending/unsigned.txt"
awk '{ printf "event7,%s,seat-%d\n", $0, NR - 1 }' "$pending/unsigned.txt" > "$pending/tickets.csv"
"$signer" sign "$key_dir/signing-secret.hex" season1 "$pending/tickets.csv" > "$pending/tickets.txt"
count=$(awk 'END { print NR }' "$pending/tickets.txt")
test "$count" -eq 100
if [ -d "$pending/tls" ]; then
  if [ -e /keys/tls ]; then mv /keys/tls "$pending/previous-tls"; fi
  mv "$pending/tls" /keys/tls
fi
chmod 600 /keys/tls/offline/root.key /keys/tls/issuer/venue.key
for service in hub gate1 gate2 dc dc2 north1 north2; do
  chmod 600 "/keys/tls/$service/key.pem"
done
if [ "$key_dir" = "$pending" ]; then
  mv "$pending/signing-public.hex" /keys/signing-public.hex
  mv "$pending/signing-secret.hex" /keys/signing-secret.hex
fi
for gate in gate1 gate2 north1 north2; do
  for role in hub gate; do
    if [ -f "$pending/$role/$gate.hex" ]; then
      mv "$pending/$role/$gate.hex" "/keys/$role/$gate.hex"
    fi
  done
done
mv "$pending/tickets-public.txt" /keys/tickets-public.txt
mv "$pending/tickets.txt" /keys/tickets.txt
chmod 600 /keys/signing-public.hex /keys/signing-secret.hex /keys/tickets-public.txt /keys/tickets.txt
printf 'lab/keys/generated/signing-public.hex\nlab/keys/generated/signing-secret.hex\n'
printf 'lab/keys/generated/tickets-public.txt\nlab/keys/generated/tickets.txt\n'
for gate in gate1 gate2 north1 north2; do
  printf 'lab/keys/generated/hub/%s.hex\nlab/keys/generated/gate/%s.hex\n' "$gate" "$gate"
done
for file in $tls_files; do
  printf 'lab/keys/generated/tls/%s\n' "$file"
done
SH
