#!/bin/sh
set -eu
export LC_ALL=C
umask 077
repo=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
tmp=$(mktemp -d "${TMPDIR:-/tmp}/gatepost-device-certs.XXXXXX")
trap 'rm -r "$tmp"' 0
trap 'exit 1' HUP INT TERM
fail() { printf 'device_certs: %s\n' "$*" >&2; exit 1; }
base=$tmp/tls
sh "$repo/lab/device-certs.sh" "$base" > "$tmp/files"
test "$(wc -l < "$tmp/files")" -eq 25 || fail 'unexpected output'
while IFS= read -r file; do
  test -s "$file" || fail 'output must contain only generated file names'
done < "$tmp/files"
test -d "$base/offline" && test -d "$base/issuer" || fail 'missing CA directories'
root=$base/offline/root.crt
issuer=$base/issuer/venue.crt

extension() {
  actual=$(openssl x509 -in "$1" -noout -ext "$2" |
    sed 's/^[[:space:]]*//; s/[[:space:]]*$//')
  expected=$(printf '%s\n%s' "$3" "$4")
  test "$actual" = "$expected" || fail "unexpected $2 in $1"
}
validity() {
  openssl x509 -in "$1" -noout -checkend "$(( ($2 - 1) * 86400 ))" >/dev/null ||
    fail "validity too short: $1"
  if openssl x509 -in "$1" -noout -checkend "$(( ($2 + 1) * 86400 ))" >/dev/null; then
    fail "validity too long: $1"
  fi
}
private_key() {
  # BSD and GNU stat have different permission switches.
  mode=$(stat -c '%a' "$1" 2>/dev/null) || mode=$(stat -f '%Lp' "$1")
  test "$mode" = 600 || fail "private key permissions: $1"
  openssl pkey -in "$1" -text_pub -noout | grep -q 'ED25519 Public-Key' ||
    fail "private key algorithm: $1"
  openssl pkey -in "$1" -pubout -outform DER > "$tmp/key-public.der"
  openssl x509 -in "$2" -pubkey -noout |
    openssl pkey -pubin -outform DER > "$tmp/cert-public.der"
  cmp -s "$tmp/key-public.der" "$tmp/cert-public.der" || fail "key mismatch: $1"
}
verify() {
  openssl verify -CAfile "$root" -untrusted "$issuer" "$@" >/dev/null 2>&1
}
openssl verify -CAfile "$root" "$root" "$issuer" >/dev/null 2>&1 || fail 'CA verification'
extension "$root" basicConstraints 'X509v3 Basic Constraints: critical' 'CA:TRUE, pathlen:1'
extension "$issuer" basicConstraints 'X509v3 Basic Constraints: critical' 'CA:TRUE, pathlen:0'
for cert in "$root" "$issuer"; do
  extension "$cert" keyUsage 'X509v3 Key Usage: critical' 'Certificate Sign, CRL Sign'
done
validity "$root" 3650
validity "$issuer" 365
private_key "$base/offline/root.key" "$root"
private_key "$base/issuer/venue.key" "$issuer"

for service in hub gate1 gate2 dc dc2 north1 north2; do
  dir=$base/$service
  test -d "$dir" || fail "missing service: $service"
  test ! -e "$dir/root.key" && test ! -e "$dir/venue.key" || fail 'CA key in service directory'
  test "$(find "$dir" -type f | wc -l)" -eq 3 || fail "unexpected material: $service"
  cmp -s "$dir/ca.pem" "$root" || fail "wrong trust anchor: $service"
  test "$(grep -c '^-----BEGIN CERTIFICATE-----$' "$dir/chain.pem")" -eq 2 ||
    fail "wrong chain length: $service"
  awk 'done { print } /-----END CERTIFICATE-----/ { done=1 }' \
    "$dir/chain.pem" > "$tmp/intermediate.pem"
  cmp -s "$tmp/intermediate.pem" "$issuer" || fail "wrong intermediate: $service"
  cert=$dir/chain.pem
  verify "$cert" || fail "leaf verification: $service"
  case "$service" in
    north1) test "$(openssl x509 -in "$cert" -noout -serial)" = serial=06 || fail 'north1 serial' ;;
    north2) test "$(openssl x509 -in "$cert" -noout -serial)" = serial=07 || fail 'north2 serial' ;;
  esac
  private_key "$dir/key.pem" "$cert"
  validity "$cert" 90
  extension "$cert" basicConstraints 'X509v3 Basic Constraints: critical' 'CA:FALSE'
  extension "$cert" keyUsage 'X509v3 Key Usage: critical' 'Digital Signature'
  case "$service" in
    hub)
      eku='TLS Web Server Authentication, TLS Web Client Authentication'
      san='DNS:hub.venue.lan, URI:urn:elsworne:gatepost:hub:hub01'
      verify -purpose sslserver -verify_hostname hub.venue.lan "$cert" || fail 'hub server purpose/DNS'
      verify -purpose sslclient "$cert" || fail 'hub client purpose'
      ;;
    gate1|gate2|north1|north2)
      eku='TLS Web Client Authentication'
      san="URI:urn:elsworne:gatepost:gate:$service"
      verify -purpose sslclient "$cert" || fail 'gate client purpose'
      if verify -purpose sslserver "$cert"; then fail 'gate accepted as server'; fi
      ;;
    dc|dc2)
      eku='TLS Web Server Authentication'
      id=dc01
      if [ "$service" = dc2 ]; then id=dc02; fi
      san="DNS:api.elsworne.example, URI:urn:elsworne:gatepost:dc:$id"
      verify -purpose sslserver -verify_hostname api.elsworne.example "$cert" || fail 'dc server purpose/DNS'
      if verify -purpose sslclient "$cert"; then fail 'dc accepted as client'; fi
      ;;
  esac
  extension "$cert" extendedKeyUsage 'X509v3 Extended Key Usage:' "$eku"
  extension "$cert" subjectAltName 'X509v3 Subject Alternative Name:' "$san"
done
# Check retained-set diagnostics without allowing the checker to alter any file.
. "$repo/lab/cert-expiry.sh"
prefix=lab/keys/generated/tls
checksums() {
  find "$base" -type f | LC_ALL=C sort | while IFS= read -r file; do
    openssl dgst -sha256 "$file"
  done
}
check_expiry() {
  expected_status=$1
  expected_line=$2
  checksums > "$tmp/before.sha256"
  if check_device_certificates "$base" "$prefix" > "$tmp/expiry.out"; then
    actual_status=0
  else
    actual_status=$?
  fi
  test "$actual_status" -eq "$expected_status" || fail 'wrong expiry status'
  printf '%s' "$expected_line" > "$tmp/expected.out"
  if [ -n "$expected_line" ]; then printf '\n' >> "$tmp/expected.out"; fi
  cmp -s "$tmp/expected.out" "$tmp/expiry.out" || fail 'wrong expiry message'
  checksums > "$tmp/after.sha256"
  cmp -s "$tmp/before.sha256" "$tmp/after.sha256" || fail 'expiry check changed a file'
}
issue_hub_for_days() {
  label=$1
  start_days=$2
  end_days=$3
  work=$tmp/issue-$label
  mkdir "$work" "$work/newcerts"
  : > "$work/index.txt"
  printf '1000\n' > "$work/serial"
  openssl req -new -key "$base/hub/key.pem" -out "$work/leaf.csr" \
    -subj '/CN=Gatepost TEST ONLY hub' >/dev/null 2>&1
  cat > "$work/leaf.ext" <<'EXT'
basicConstraints=critical,CA:FALSE
keyUsage=critical,digitalSignature
extendedKeyUsage=serverAuth,clientAuth
subjectAltName=DNS:hub.venue.lan,URI:urn:elsworne:gatepost:hub:hub01
subjectKeyIdentifier=hash
authorityKeyIdentifier=keyid,issuer
EXT
  cat > "$work/ca.cnf" <<EOF
[ ca ]
default_ca = venue
[ venue ]
database = $work/index.txt
serial = $work/serial
new_certs_dir = $work/newcerts
certificate = $base/issuer/venue.crt
private_key = $base/issuer/venue.key
default_md = default
policy = names
copy_extensions = none
[ names ]
commonName = supplied
EOF
  set -- $(python3 - "$start_days" "$end_days" <<'PY'
import datetime
import sys
now = datetime.datetime.now(datetime.timezone.utc)
for days in sys.argv[1:]:
    print((now + datetime.timedelta(days=int(days))).strftime('%y%m%d%H%M%SZ'))
PY
)
  openssl ca -batch -notext -config "$work/ca.cnf" -in "$work/leaf.csr" \
    -out "$work/leaf.crt" -startdate "$1" -enddate "$2" \
    -extfile "$work/leaf.ext" >/dev/null 2>&1
  cat "$work/leaf.crt" "$issuer" > "$base/hub/chain.pem"
}
check_expiry 0 ''
cp "$base/hub/chain.pem" "$tmp/hub.chain.pem"
printf 'not a certificate\n' > "$base/hub/chain.pem"
check_expiry 1 "$prefix/hub/chain.pem: unreadable"
cp "$tmp/hub.chain.pem" "$base/hub/chain.pem"
issue_hub_for_days two -1 2
check_expiry 1 "$prefix/hub/chain.pem: expires in 1 day"
issue_hub_for_days five -1 5
check_expiry 1 "$prefix/hub/chain.pem: expires in 4 days"
issue_hub_for_days expired -2 -1
check_expiry 1 "$prefix/hub/chain.pem: expired"
# The retained-set check must inspect both north leaves too.
cp "$base/north1/chain.pem" "$tmp/north1.chain.pem"
cp "$base/north2/chain.pem" "$tmp/north2.chain.pem"
cp "$base/hub/chain.pem" "$base/north1/chain.pem"
cp "$base/hub/chain.pem" "$base/north2/chain.pem"
check_expiry 1 "$(printf '%s\n%s\n%s' \
  "$prefix/hub/chain.pem: expired" \
  "$prefix/north1/chain.pem: expired" \
  "$prefix/north2/chain.pem: expired")"
cp "$tmp/north1.chain.pem" "$base/north1/chain.pem"
cp "$tmp/north2.chain.pem" "$base/north2/chain.pem"
# The issuing helper must not overwrite an existing PKI, even a partial one.
cp "$base/offline/root.key" "$tmp/original.key"
if sh "$repo/lab/device-certs.sh" "$base" > "$tmp/retry.log" 2>&1; then
  fail 'overwrote an existing PKI'
fi
rm "$base/gate1/chain.pem"
if sh "$repo/lab/device-certs.sh" "$base" > "$tmp/retry.log" 2>&1; then
  fail 'overwrote a partial PKI'
fi
cmp -s "$tmp/original.key" "$base/offline/root.key" || fail 'changed root key on refusal'
printf 'device_certs: OK\n'
