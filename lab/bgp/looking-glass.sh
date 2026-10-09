#!/bin/sh
set -eu
# Stands for the operators' public read-only route query pages.
if [ "$#" -ne 2 ]; then
  printf 'usage: %s fibre|mobile IPv4_PREFIX\n' "$0" >&2
  exit 2
fi
case "$1" in
  fibre|mobile) operator=$1 ;;
  *) printf 'invalid operator: expected fibre or mobile\n' >&2; exit 2 ;;
esac
prefix=$2
# Validate before constructing the sole vtysh command; reject command separators too.
if ! printf '%s\n' "$prefix" | LC_ALL=C awk '
  NR != 1 { bad = 1 }
  {
    if (split($0, parts, "/") != 2 || parts[2] !~ /^[0-9]+$/ ||
        parts[2] ~ /^0[0-9]/ || length(parts[2]) > 2 || parts[2] + 0 > 32) {
      bad = 1; next
    }
    if (split(parts[1], octets, ".") != 4) { bad = 1; next }
    for (i = 1; i <= 4; i++)
      if (octets[i] !~ /^[0-9]+$/ || octets[i] ~ /^0[0-9]/ ||
          length(octets[i]) > 3 || octets[i] + 0 > 255)
        bad = 1
  }
  END { exit bad || NR != 1 }'; then
  printf 'invalid IPv4 prefix\n' >&2
  exit 2
fi
cd "$(dirname "$0")/../.."
exec docker compose -f lab/bgp.yaml exec -T "$operator" vtysh -c "show ip bgp $prefix"
