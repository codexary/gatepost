#!/bin/sh
set -eu
export LC_ALL=C
cd "$(dirname "$0")/.."
compose='docker compose -f lab/bgp.yaml'
stage=readiness
failed=0
completed=0
rules=
fibre_if=
mobile_if=
route_removed=0
snat_removed=0
tag=bgp-paths-$$

run() {
  service=$1
  shift
  $compose exec -T "$service" env LC_ALL=C "$@"
}

now_ms() {
  run hub python3 -c 'import time; print(time.monotonic_ns() // 1000000)'
}

report() {
  if [ "$2" -eq 1 ]; then
    printf '%s: ok\n' "$1"
  else
    printf '%s: FAIL\n' "$1"
    failed=$((failed + 1))
  fi
}

remove_rule() {
  # fibre-access shares AS 64496's network namespace; no FRR packages are changed.
  run fibre-access sh -s -- "$1" "$fibre_if" "$tag" <<'SH'
set -eu
case "$1" in
  forward_in) set -- FORWARD -i "$2" -m comment --comment "$3" -j DROP ;;
  forward_out) set -- FORWARD -o "$2" -m comment --comment "$3" -j DROP ;;
  input) set -- INPUT -i "$2" -m comment --comment "$3" -j DROP ;;
  output) set -- OUTPUT -o "$2" -m comment --comment "$3" -j DROP ;;
  *) exit 1 ;;
esac
status=0
iptables -w -C "$@" 2>/dev/null || status=$?
case "$status" in
  0) iptables -w -D "$@" ;;
  1) iptables -w -S "$1" >/dev/null ;;
  *) exit "$status" ;;
esac
SH
}

remove_cut() {
  remaining=
  cut_failed=0
  for entry in $rules; do
    if remove_rule "$entry"; then
      :
    else
      printf 'cleanup %s: FAIL\n' "$entry" >&2
      remaining="$remaining $entry"
      cut_failed=1
    fi
  done
  rules=$remaining
  return "$cut_failed"
}

restore_snat() {
  [ "$snat_removed" -ne 0 ] || return 0
  # Check first: a signal may have arrived before removal, or just after restoration.
  if run venue-edge sh -s -- "$mobile_if" <<'SH'
set -eu
set -- POSTROUTING -s 198.51.100.0/29 -o "$1" -j SNAT --to-source 192.0.2.130
status=0
iptables -w -t nat -C "$@" 2>/dev/null || status=$?
case "$status" in
  0) : ;;
  1) iptables -w -t nat -A "$@" ;;
  *) exit "$status" ;;
esac
SH
  then
    snat_removed=0
  else
    printf 'cleanup SNAT: FAIL\n' >&2
    return 1
  fi
}

restore_route() {
  [ "$route_removed" -ne 0 ] || return 0
  if run venue-edge ip route replace default via 192.0.2.3 metric 100; then
    route_removed=0
  else
    printf 'cleanup fibre default: FAIL\n' >&2
    return 1
  fi
}

cleanup() {
  status=$?
  trap - 0
  trap '' HUP INT TERM
  if ! restore_snat; then failed=$((failed + 1)); status=1; fi
  if ! remove_cut; then failed=$((failed + 1)); status=1; fi
  if ! restore_route; then failed=$((failed + 1)); status=1; fi
  if [ "$completed" -eq 0 ]; then
    printf '%s: FAIL (setup or command failed, status %s)\n' "$stage" "$status" >&2
    failed=$((failed + 1))
    status=1
  fi
  printf 'result: %s checks failed\n' "$failed"
  if [ "$failed" -ne 0 ]; then status=1; fi
  exit "$status"
}
trap cleanup 0
trap 'exit 1' HUP INT TERM

established() {
  # FRR's State/PfxRcd column is a received-prefix count only for Established peers.
  # Require both configured neighbours and reject missing, duplicate or extra peers.
  printf '%s\n' "$1" | awk -v first="$2" -v first_as="$3" \
    -v second="$4" -v second_as="$5" '
    $1 == "Neighbor" {
      for (i = 1; i <= NF; i++) if ($i == "State/PfxRcd") state = i
    }
    $1 ~ /^[0-9]+[.][0-9]+[.][0-9]+[.][0-9]+$/ {
      seen[$1]++; count++
      if (!state || $state !~ /^[0-9]+$/ || $2 != 4) bad = 1
      if (!(($1 == first && $3 == first_as) || ($1 == second && $3 == second_as)))
        bad = 1
    }
    END { exit bad || count != 2 || seen[first] != 1 || seen[second] != 1 }'
}

all_established() {
  [ "$summary_status" -eq 0 ] || return 1
  established "$fibre_summary" 192.0.2.19 64497 192.0.2.43 64500 || return 1
  established "$mobile_summary" 192.0.2.18 64496 192.0.2.27 64498 || return 1
  established "$transit_summary" 192.0.2.26 64497 192.0.2.35 64500 || return 1
  established "$dc_summary" 192.0.2.42 64496 192.0.2.34 64498
}

parse_paths() {
  # Parse detailed `show ip bgp PREFIX`, not a separately maintained path description.
  # An AS_PATH line belongs to the following Origin line with valid/best attributes.
  printf '%s\n' "$1" | awk -v prefix="$2" '
    $1 == "BGP" && $2 == "routing" && $3 == "table" && $4 == "entry" {
      header = ($6 == prefix ","); path = ""
    }
    header && /^  [0-9]+([[:space:]]+[0-9]+)*[[:space:]]*$/ {
      path = $1; for (i = 2; i <= NF; i++) path = path " " $i
    }
    header && path != "" && /^[[:space:]]+Origin / {
      valid = 0; best = 0
      for (i = 1; i <= NF; i++) {
        token = $i; gsub(/,/, "", token)
        if (token == "valid") valid = 1
        if (token == "best") best = 1
      }
      if (valid) print (best ? "best|" : "valid|") path
      path = ""
    }'
}

read_paths() {
  fibre_paths=$(parse_paths "$fibre_raw" 203.0.113.0/24)
  mobile_paths=$(parse_paths "$mobile_raw" 203.0.113.0/24)
  fibre_best=$(printf '%s\n' "$fibre_paths" | awk -F '|' '$1 == "best" { print $2 }')
  mobile_best=$(printf '%s\n' "$mobile_paths" | awk -F '|' '$1 == "best" { print $2 }')
  mobile_other=$(printf '%s\n' "$mobile_paths" | awk -F '|' '
    $1 == "valid" && $2 == "64498 64500" { print $2 }')
  fibre_ok=0
  mobile_ok=0
  if [ "$fibre_best" = 64500 ]; then fibre_ok=1; fi
  if [ "$mobile_best" = '64496 64500' ] && [ "$mobile_other" = '64498 64500' ]; then
    mobile_ok=1
  fi
}

find_interface() {
  addresses=$(run "$1" ip -o -4 addr show) || return 1
  printf '%s\n' "$addresses" | awk -v address="$2" '
    $4 == address { sub(/@.*/, "", $2); dev = $2; count++ }
    END { if (count != 1) exit 1; print dev }'
}

request() {
  curl_status=0
  # Each invocation opens a fresh connection; no pre-change conntrack entry is reused.
  http_status=$(run hub curl --noproxy '*' -s -m 3 -o /dev/null -w '%{http_code}' \
    -H "If-None-Match: $etag" http://203.0.113.10:8080/tickets.gpb) || curl_status=$?
}

count_requests() {
  api_logs=$($compose logs --no-color --no-log-prefix api) || return 1
  printf '%s\n' "$api_logs" | awk '
    $1 == "192.0.2.130" && $2 == "-" && $3 == "-" &&
      /\] "GET \/tickets[.]gpb HTTP\/1[.]1" 304 / { count++ }
    END { print count + 0 }'
}

cut_packets() {
  counters=$(run fibre-access iptables -w -nvx -L FORWARD) || return 1
  printf '%s\n' "$counters" | awk -v tag="$tag" -v dev="$fibre_if" '
    $3 == "DROP" && $7 == dev && index($0, "/* " tag " */") {
      count++; packets = $1
    }
    END { if (count != 1) exit 1; print packets }'
}

printf 'kernel='
run hub uname -srm
stage='wait for both operator best paths'
started=$(now_ms)
while :; do
  path_status=0
  fibre_raw=$(sh lab/bgp/looking-glass.sh fibre 203.0.113.0/24) || path_status=$?
  mobile_raw=$(sh lab/bgp/looking-glass.sh mobile 203.0.113.0/24) || path_status=$?
  read_paths
  elapsed=$(($(now_ms) - started))
  if [ "$elapsed" -le 60000 ] && [ "$path_status" -eq 0 ] &&
      [ -n "$fibre_best" ] && [ -n "$mobile_best" ]; then break; fi
  [ "$elapsed" -lt 60000 ] || exit 1
  sleep 0.5
done

stage='1: every BGP session is Established'
summary_status=0
fibre_summary=$(run fibre vtysh -c 'show bgp summary') || summary_status=$?
mobile_summary=$(run mobile vtysh -c 'show bgp summary') || summary_status=$?
transit_summary=$(run transit vtysh -c 'show bgp summary') || summary_status=$?
dc_summary=$(run dc vtysh -c 'show bgp summary') || summary_status=$?
printf 'fibre: show bgp summary\n%s\n' "$fibre_summary"
printf 'mobile: show bgp summary\n%s\n' "$mobile_summary"
printf 'transit: show bgp summary\n%s\n' "$transit_summary"
printf 'dc: show bgp summary\n%s\n' "$dc_summary"
printf 'summary command status: %s\n' "$summary_status"
sessions_ok=0
if all_established; then sessions_ok=1; fi
report "$stage" "$sessions_ok"
if [ "$sessions_ok" -ne 1 ]; then completed=1; exit 1; fi

stage='read the two operator looking glasses'
started=$(now_ms)
while :; do
  fibre_raw=$(sh lab/bgp/looking-glass.sh fibre 203.0.113.0/24)
  mobile_raw=$(sh lab/bgp/looking-glass.sh mobile 203.0.113.0/24)
  read_paths
  elapsed=$(($(now_ms) - started))
  if [ "$fibre_ok" -eq 1 ] && [ "$mobile_ok" -eq 1 ]; then break; fi
  [ "$elapsed" -lt 60000 ] || break
  sleep 0.5
done
printf 'fibre looking glass: 203.0.113.0/24\n%s\n' "$fibre_raw"
printf 'mobile looking glass: 203.0.113.0/24\n%s\n' "$mobile_raw"
read_paths
if [ "$elapsed" -gt 60000 ]; then fibre_ok=0; mobile_ok=0; fi
report '2: fibre best AS_PATH is 64500' "$fibre_ok"
report '3: mobile best is 64496 64500, with valid alternative 64498 64500' "$mobile_ok"
both_ok=0
if [ "$fibre_ok" -eq 1 ] && [ "$mobile_ok" -eq 1 ]; then
  both_ok=1
  printf 'both exits reach 203.0.113.0/24 through AS 64496: fibre="%s", mobile="%s"\n' \
    "$fibre_best" "$mobile_best"
fi
report '4: the two exits share the fibre operator backbone' "$both_ok"
if [ "$both_ok" -ne 1 ]; then completed=1; exit 1; fi

stage='confirm the return path and HTTP readiness'
started=$(now_ms)
while :; do
  return_raw=$(run dc vtysh -c 'show ip bgp 198.51.100.0/24')
  return_paths=$(parse_paths "$return_raw" 198.51.100.0/24)
  return_best=$(printf '%s\n' "$return_paths" | awk -F '|' '$1 == "best" { print $2 }')
  elapsed=$(($(now_ms) - started))
  if [ "$return_best" = 64496 ]; then break; fi
  [ "$elapsed" -lt 60000 ] || break
  sleep 0.5
done
printf 'dc: show ip bgp 198.51.100.0/24\n%s\n' "$return_raw"
[ "$return_best" = 64496 ]
[ "$elapsed" -le 60000 ]
etag=$(run hub python3 -c '
from hashlib import sha256
from pathlib import Path
print("\"" + sha256(Path("/src/lab/data/tickets.gpb").read_bytes()).hexdigest() + "\"")')
started=$(now_ms)
while :; do
  request
  elapsed=$(($(now_ms) - started))
  if [ "$elapsed" -le 30000 ] && [ "$curl_status" -eq 0 ] &&
      [ "$http_status" = 304 ]; then break; fi
  if [ "$elapsed" -ge 30000 ]; then
    printf 'HTTP readiness: FAIL (curl status %s, HTTP %s)\n' "$curl_status" "$http_status"
    exit 1
  fi
  sleep 0.2
done
printf 'HTTP readiness: ok (curl status %s, HTTP %s)\n' "$curl_status" "$http_status"
fibre_if=$(find_interface fibre-access 192.0.2.3/29)
mobile_if=$(find_interface venue-edge 192.0.2.10/29)
run venue-edge iptables -w -t nat -C POSTROUTING -s 198.51.100.0/29 \
  -o "$mobile_if" -j SNAT --to-source 192.0.2.130

stage='cut the venue fibre access on AS 64496'
# Register all mutations first so interruption or partial failure is recoverable.
rules='input output forward_out forward_in'
run fibre-access sh -s -- "$fibre_if" "$tag" <<'SH'
set -eu
iptables -w -I FORWARD -i "$1" -m comment --comment "$2" -j DROP
iptables -w -I FORWARD -o "$1" -m comment --comment "$2" -j DROP
iptables -w -I INPUT -i "$1" -m comment --comment "$2" -j DROP
iptables -w -I OUTPUT -o "$1" -m comment --comment "$2" -j DROP
SH
link=$(run fibre-access ip link show dev "$fibre_if")
printf '%s\n' "$link" | grep -Eq ' state UP([[:space:]]|$)'
printf 'fibre access interface remains UP: ok\n'
route_removed=1
run venue-edge ip route del default via 192.0.2.3 metric 100
route=$(run venue-edge ip route get 203.0.113.10)
printf 'venue-edge route: %s\n' "$route"
case " $route " in *' via 192.0.2.11 '*) : ;; *) exit 1 ;; esac
snat_removed=1
run venue-edge iptables -w -t nat -D POSTROUTING -s 198.51.100.0/29 \
  -o "$mobile_if" -j SNAT --to-source 192.0.2.130

stage='5: without SNAT the request times out through the cut fibre return path'
before=$(cut_packets)
request
after=$(cut_packets)
printf 'without SNAT: curl status %s, HTTP %s\n' "$curl_status" "$http_status"
printf 'cut fibre access towards 198.51.100.0/29: %s packets dropped during request\n' \
  "$((after - before))"
timeout_ok=0
if [ "$curl_status" -eq 28 ] && [ "$after" -gt "$before" ]; then
  timeout_ok=1
  printf 'reply goes back towards the venue fibre block through the cut access (AS_PATH "%s")\n' \
    "$return_best"
fi
report "$stage" "$timeout_ok"

stage='6: SNAT restores HTTP with source 192.0.2.130 while fibre access stays cut'
baseline=$(count_requests)
restore_snat
request
printf 'with SNAT: curl status %s, HTTP %s\n' "$curl_status" "$http_status"
started=$(now_ms)
source_ok=0
while :; do
  current=$(count_requests)
  gained=$((current - baseline))
  elapsed=$(($(now_ms) - started))
  if [ "$gained" -ge 1 ] && [ "$elapsed" -le 5000 ]; then source_ok=1; break; fi
  [ "$elapsed" -lt 5000 ] || break
  sleep 0.1
done
printf 'API requests from 192.0.2.130: start=%s end=%s since_step_6=%s\n' \
  "$baseline" "$current" "$gained"
snat_ok=0
if [ "$curl_status" -eq 0 ] && [ "$http_status" = 304 ] && [ "$source_ok" -eq 1 ]; then
  snat_ok=1
fi
report "$stage" "$snat_ok"

stage='7: restore fibre access, both defaults and SNAT'
remove_cut
restore_route
run venue-edge iptables -w -t nat -C POSTROUTING -s 198.51.100.0/29 \
  -o "$mobile_if" -j SNAT --to-source 192.0.2.130
defaults=$(run venue-edge ip -4 route show default)
printf 'restored venue-edge defaults:\n%s\n' "$defaults"
restored=0
if printf '%s\n' "$defaults" | awk '
  $1 == "default" && $2 == "via" {
    for (i = 4; i < NF; i++) if ($i == "metric") {
      if ($3 == "192.0.2.3" && $(i+1) == 100) fibre++
      if ($3 == "192.0.2.11" && $(i+1) == 400) mobile++
    }
    count++
  }
  END { exit count != 2 || fibre != 1 || mobile != 1 }'; then restored=1; fi
report "$stage" "$restored"
completed=1
