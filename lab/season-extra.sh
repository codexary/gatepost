#!/bin/sh
# Shared by drills run from the repository root; caller sets compose.
season_extra=lab/dc-runtime/season-extra.txt

# The stub polls this file, so never change it in place: write a temporary file in the same
# directory, check it, then rename it over the old one.
season_extra_install() {
  install_tmp=$(mktemp lab/dc-runtime/.season-extra.XXXXXX) || return 1
  if cat "$@" > "$install_tmp" &&
      [ "$(cat "$@" | wc -c)" -eq "$(wc -c < "$install_tmp")" ] &&
      chmod 644 "$install_tmp" && mv -f "$install_tmp" "$season_extra"; then
    return 0
  fi
  rm -f "$install_tmp"
  return 1
}

# Publish exactly the contents of $1.
season_extra_replace() { season_extra_install "$1"; }

# Publish the current lines followed by the lines in $1.
season_extra_append() { season_extra_install "$season_extra" "$1"; }

season_served_file() {
  $compose exec -T gate1 curl -fsS --noproxy '*' --max-time 30 \
    --cacert /etc/gatepost/tls/ca.pem \
    --cert /etc/gatepost/tls/chain.pem --key /etc/gatepost/tls/key.pem \
    --connect-to hub.venue.lan:8444:10.77.20.10:8444 \
    https://hub.venue.lan:8444/tickets > "$1"
}

season_served_etag() {
  $compose exec -T gate1 curl -fsS --noproxy '*' --max-time 10 \
    --cacert /etc/gatepost/tls/ca.pem \
    --cert /etc/gatepost/tls/chain.pem --key /etc/gatepost/tls/key.pem \
    --connect-to hub.venue.lan:8444:10.77.20.10:8444 \
    -H 'Range: bytes=0-' -o /dev/null -D - https://hub.venue.lan:8444/tickets |
    tr -d '\r' | awk 'tolower($1) == "etag:" { print $2; exit }'
}

season_hub_lines() {
  $compose logs --no-color --no-log-prefix hub | awk 'END { print NR + 0 }'
}

season_wait_hub() {
  first=$1 expected_count=$2 expected_hash=$3 deadline=$4
  while [ "$(date +%s)" -lt "$deadline" ]; do
    if $compose logs --no-color --no-log-prefix hub | awk -v first="$first" \
        -v count="tickets=$expected_count" '
        NR > first && /event=season_list state=installed / && index(" " $0 " ", " " count " ") { found=1 }
        END { exit !found }'; then
      served=$(season_served_etag 2>/dev/null || :)
      if [ "$served" = "\"$expected_hash\"" ]; then return 0; fi
    fi
    sleep 1
  done
  printf 'season: hub did not install %s tickets with ETag "%s" before deadline\n' \
    "$expected_count" "$expected_hash" >&2
  return 1
}

season_wait_gate() {
  gate=$1 expected_hash=$2 deadline=$3
  while [ "$(date +%s)" -lt "$deadline" ]; do
    gate_etag=$($compose exec -T "$gate" cat /var/lib/gatepost/tickets.txt.etag 2>/dev/null || :)
    if [ "$gate_etag" = "\"$expected_hash\"" ]; then return 0; fi
    sleep 1
  done
  printf 'season: %s did not install hub ETag "%s" before deadline\n' "$gate" "$expected_hash" >&2
  return 1
}
