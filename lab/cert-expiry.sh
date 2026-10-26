#!/bin/sh
# Check the certificates in a complete, retained lab TLS set.
check_device_certificates() (
  cert_dir=$1
  display_prefix=$2
  failed=0
  for path in offline/root.crt issuer/venue.crt \
      hub/chain.pem gate1/chain.pem gate2/chain.pem dc/chain.pem dc2/chain.pem \
      north1/chain.pem north2/chain.pem; do
    cert=$cert_dir/$path
    if ! openssl x509 -in "$cert" -noout >/dev/null 2>&1; then
      printf '%s/%s: unreadable\n' "$display_prefix" "$path"
      failed=1
      continue
    fi
    if ! openssl x509 -in "$cert" -noout -checkend 0 >/dev/null 2>&1; then
      printf '%s/%s: expired\n' "$display_prefix" "$path"
      failed=1
      continue
    fi
    for n in 1 2 3 4 5 6 7; do
      if ! openssl x509 -in "$cert" -noout -checkend "$((n * 86400))" >/dev/null 2>&1; then
        days=$((n - 1))
        case $days in
          0) message='expires within a day' ;;
          1) message='expires in 1 day' ;;
          *) message="expires in $days days" ;;
        esac
        printf '%s/%s: %s\n' "$display_prefix" "$path" "$message"
        failed=1
        break
      fi
    done
  done
  return "$failed"
)
