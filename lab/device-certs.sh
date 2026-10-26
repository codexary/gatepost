#!/bin/sh
# TEST ONLY: a private CA and separate credentials for each lab service.
set -eu
export LC_ALL=C
umask 077
if [ "$#" -ne 1 ] || [ -z "$1" ]; then
  printf 'usage: sh lab/device-certs.sh <directory>\n' >&2
  exit 2
fi
base=$1
mkdir -p "$base"
for entry in "$base"/* "$base"/.[!.]* "$base"/..?*; do
  if [ -e "$entry" ] || [ -L "$entry" ]; then
    printf 'device-certs: destination must be empty: %s\n' "$base" >&2
    exit 1
  fi
done
chmod 700 "$base"
pending=$(mktemp -d "$base/.prepare.XXXXXX")
trap 'rm -r "$pending"' 0
trap 'exit 1' HUP INT TERM
mkdir "$base/offline" "$base/issuer"
root=$base/offline
issuer=$base/issuer
# Suppress OpenSSL request diagnostics; successful output is file names only.
openssl genpkey -algorithm ED25519 -out "$root/root.key" >/dev/null 2>&1
openssl req -new -x509 -key "$root/root.key" -out "$root/root.crt" \
  -days 3650 -subj '/CN=Gatepost TEST ONLY Root CA' \
  -addext 'basicConstraints=critical,CA:TRUE,pathlen:1' \
  -addext 'keyUsage=critical,keyCertSign,cRLSign' \
  -addext 'subjectKeyIdentifier=hash' >/dev/null 2>&1
openssl genpkey -algorithm ED25519 -out "$issuer/venue.key" >/dev/null 2>&1
openssl req -new -key "$issuer/venue.key" -out "$pending/venue.csr" \
  -subj '/CN=Gatepost TEST ONLY Venue Intermediate' >/dev/null 2>&1
cat > "$pending/ca.ext" <<'EXT'
basicConstraints=critical,CA:TRUE,pathlen:0
keyUsage=critical,keyCertSign,cRLSign
subjectKeyIdentifier=hash
authorityKeyIdentifier=keyid,issuer
EXT
openssl x509 -req -in "$pending/venue.csr" -CA "$root/root.crt" \
  -CAkey "$root/root.key" -set_serial 1 -out "$issuer/venue.crt" \
  -days 365 -extfile "$pending/ca.ext" >/dev/null 2>&1

issue() {
  name=$1; serial=$2; eku=$3; san=$4
  service=$base/$name
  mkdir "$service"
  openssl genpkey -algorithm ED25519 -out "$service/key.pem" >/dev/null 2>&1
  openssl req -new -key "$service/key.pem" -out "$pending/leaf.csr" \
    -subj "/CN=Gatepost TEST ONLY $name" >/dev/null 2>&1
  cat > "$pending/leaf.ext" <<EXT
basicConstraints=critical,CA:FALSE
keyUsage=critical,digitalSignature
extendedKeyUsage=$eku
subjectAltName=$san
subjectKeyIdentifier=hash
authorityKeyIdentifier=keyid,issuer
EXT
  openssl x509 -req -in "$pending/leaf.csr" -CA "$issuer/venue.crt" \
    -CAkey "$issuer/venue.key" -set_serial "$serial" -out "$pending/leaf.crt" \
    -days 90 -extfile "$pending/leaf.ext" >/dev/null 2>&1
  cat "$pending/leaf.crt" "$issuer/venue.crt" > "$service/chain.pem"
  cp "$root/root.crt" "$service/ca.pem"
  chmod 600 "$service/key.pem"
}
issue hub 1 serverAuth,clientAuth 'DNS:hub.venue.lan,URI:urn:elsworne:gatepost:hub:hub01'
issue gate1 2 clientAuth 'URI:urn:elsworne:gatepost:gate:gate1'
issue gate2 3 clientAuth 'URI:urn:elsworne:gatepost:gate:gate2'
issue dc 4 serverAuth 'DNS:api.elsworne.example,URI:urn:elsworne:gatepost:dc:dc01'
issue dc2 5 serverAuth 'DNS:api.elsworne.example,URI:urn:elsworne:gatepost:dc:dc02'
issue north1 6 clientAuth 'URI:urn:elsworne:gatepost:gate:north1'
issue north2 7 clientAuth 'URI:urn:elsworne:gatepost:gate:north2'
chmod 600 "$root/root.key" "$issuer/venue.key"
printf '%s\n' "$root/root.key" "$root/root.crt" "$issuer/venue.key" "$issuer/venue.crt"
for name in hub gate1 gate2 dc dc2 north1 north2; do
  printf '%s\n' "$base/$name/key.pem" "$base/$name/chain.pem" "$base/$name/ca.pem"
done
