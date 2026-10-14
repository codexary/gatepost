#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
compose='docker compose -f lab/compose.yaml'
laptop=gatepost-venue-staff-laptop-1
network=gatepost-venue_gates
laptop_dev=
connected=0
route_removed=0
failed=0
barcode=20
# Seconds the laptop stays on the gates segment after the checks; at the venue it stayed for minutes.
hold=${HOLD:-30}

cleanup() {
  if [ -n "$laptop_dev" ]; then
    $compose exec -T staff-laptop sh -c 'kill $(pidof arping)' >/dev/null 2>&1 || true
    $compose exec -T staff-laptop ip addr del 10.77.10.11/24 dev "$laptop_dev" >/dev/null 2>&1 || true
  fi
  if [ "$connected" -eq 1 ]; then
    docker network disconnect "$network" "$laptop" >/dev/null 2>&1 || true
  fi
  if [ "$route_removed" -eq 1 ]; then
    $compose exec -T staff-laptop ip route replace 10.77.10.0/24 via 10.77.20.2 >/dev/null 2>&1 || true
  fi
}
trap cleanup EXIT

now_ms() {
  ns=$($compose exec -T hub date +%s%N)
  printf '%s\n' "$((ns / 1000000))"
}

seconds() {
  awk -v ms="$1" 'BEGIN { printf "%.1f", ms / 1000 }'
}

scan() {
  ticket=$(awk -v row="$((barcode + 1))" 'NR == row { print; exit }' lab/keys/generated/tickets.txt)
  test -n "$ticket"
  $compose exec -T gate1 sh -c 'printf "%s\n" "$1" > /proc/1/fd/0' sh "$ticket"
  barcode=$((barcode + 1))
}

new_logs() {
  all_logs=$($compose logs --no-log-prefix gate1)
  printf '%s\n' "$all_logs" | awk -v start="$log_start" 'NR > start'
}

entry() {
  $compose exec -T "$sender" ip neigh show 10.77.10.11 dev "$dev"
}

has_mac() {
  printf '%s\n' "$neighbour" | awk -v mac="$1" '
    { for (i = 1; i < NF; i++) if ($i == "lladdr" && $(i + 1) == mac) found = 1 }
    END { exit !found }'
}

report() {
  if [ "$2" -ge 0 ]; then
    printf '%s after %s s: ok\n' "$1" "$(seconds "$2")"
  else
    printf '%s after %s s: FAIL\n' "$1" "$(seconds "$3")"
    failed=$((failed + 1))
  fi
}

ready_start=$(date +%s)
while :; do
  if $compose exec -T gate1 sh -c '
    ip -o -4 addr show dev eth0 | grep -q " inet 10.77.10.11/24 " &&
      [ "$(readlink /proc/1/exe)" = /src/build/debug/gated ]'; then
    break
  fi
  if [ "$(($(date +%s) - ready_start))" -ge 30 ]; then
    printf 'gate1 not ready after 30 s: FAIL\n' >&2
    exit 1
  fi
  sleep 1
done

hub_route=$($compose exec -T hub ip route get 10.77.10.11)
hub_route=$(printf '%s\n' "$hub_route" | sed -n '1{s/ uid [0-9]*//;s/ *$//;p;}')
case " $hub_route " in
  *' via '*)
    sender=router
    sender_route=$($compose exec -T router ip route get 10.77.10.11)
    ;;
  *)
    sender=hub
    sender_route=$hub_route
    ;;
esac
dev=$(printf '%s\n' "$sender_route" | awk '{ for (i = 1; i < NF; i++) if ($i == "dev") { print $(i+1); exit } }')
printf 'route from hub to gate1: %s (neighbour entry on %s %s)\n' "$hub_route" "$sender" "$dev"
gate_mac=$($compose exec -T gate1 cat /sys/class/net/eth0/address)
all_logs=$($compose logs --no-log-prefix gate1)
log_start=$(printf '%s' "$all_logs" | awk 'END { print NR + 0 }')

baseline_start=$(now_ms)
scan
baseline_ok=0
while :; do
  logs=$(new_logs)
  neighbour=$(entry)
  elapsed=$(($(now_ms) - baseline_start))
  if printf '%s\n' "$logs" | grep -q 'state=offline'; then
    break
  fi
  if [ "$elapsed" -le 10000 ] && has_mac "$gate_mac" &&
      printf '%s\n' "$logs" | grep -Eq '^(ACCEPT|REJECT)$'; then
    baseline_ok=1
    break
  fi
  [ "$elapsed" -lt 10000 ] || break
  sleep 1
done
if [ "$baseline_ok" -eq 1 ]; then
  printf 'before: gate1 online; %s %s entry for 10.77.10.11 is %s\n' "$sender" "$dev" "$gate_mac"
else
  printf 'before: gate1 online and neighbour entry check after %s s: FAIL\n' "$(seconds "$elapsed")"
  failed=$((failed + 1))
fi

$compose exec -T staff-laptop ip route del 10.77.10.0/24 via 10.77.20.2
route_removed=1
docker network connect "$network" "$laptop"
connected=1
laptop_addresses=$($compose exec -T staff-laptop ip -o -4 addr show)
laptop_dev=$(printf '%s\n' "$laptop_addresses" | awk '
  $4 ~ /^10\.77\.10\./ { sub(/@.*/, "", $2); print $2; exit }')
[ -n "$laptop_dev" ]
all_logs=$($compose logs --no-log-prefix gate1)
log_start=$(printf '%s' "$all_logs" | awk 'END { print NR + 0 }')
$compose exec -T staff-laptop ip addr add 10.77.10.11/24 dev "$laptop_dev"
laptop_mac=$($compose exec -T staff-laptop cat "/sys/class/net/$laptop_dev/address")
conflict_start=$(now_ms)
# The announcements go out in the background so the checks below start timing at the first one.
$compose exec -T -d staff-laptop arping -q -U -I "$laptop_dev" -c 3 10.77.10.11
# The laptop keeps sending ARP while it is connected.
$compose exec -T -d staff-laptop arping -q -s 10.77.10.11 -I "$laptop_dev" -i 5 10.77.10.2
scan_start=-1
entry_time=-1
offline_time=-1
conflict_time=-1
entry_wait=0
offline_wait=0
conflict_wait=0

# Observe all three deadlines together, including the address-conflict log.
while :; do
  neighbour=$(entry)
  logs=$(new_logs)
  now=$(now_ms)
  elapsed=$((now - conflict_start))
  if [ "$entry_time" -lt 0 ] && [ "$entry_wait" -lt 5000 ]; then
    entry_wait=$elapsed
    if [ "$elapsed" -le 5000 ] && has_mac "$laptop_mac"; then
      entry_time=$elapsed
    fi
  fi
  if [ "$scan_start" -ge 0 ] && [ "$offline_time" -lt 0 ] && [ "$offline_wait" -lt 10000 ]; then
    offline_wait=$((now - scan_start))
    offline_line=$(printf '%s\n' "$logs" | awk '
      /event=hub_link gate=gate1 state=offline([[:space:]]|$)/ { print NR; exit }')
    if [ "$offline_wait" -le 10000 ] && [ -n "$offline_line" ]; then
      offline_time=$elapsed
    fi
  fi
  if [ "$conflict_time" -lt 0 ] && [ "$conflict_wait" -lt 5000 ]; then
    conflict_wait=$elapsed
    if [ "$elapsed" -le 5000 ] && printf '%s\n' "$logs" | awk -v mac="$laptop_mac" '
      /event=address_conflict([[:space:]]|$)/ {
        ip = 0; other = 0
        for (i = 1; i <= NF; i++) {
          if ($i == "ip=10.77.10.11") ip = 1
          if ($i == "mac=" mac) other = 1
        }
        if (ip && other) found = 1
      }
      END { exit !found }'; then
      conflict_time=$elapsed
    fi
  fi
  if [ "$scan_start" -lt 0 ] && { [ "$entry_time" -ge 0 ] || [ "$entry_wait" -ge 5000 ]; }; then
    scan_start=$(now_ms)
    scan
  fi
  if { [ "$entry_time" -ge 0 ] || [ "$entry_wait" -ge 5000 ]; } &&
      { [ "$offline_time" -ge 0 ] || [ "$offline_wait" -ge 10000 ]; } &&
      { [ "$conflict_time" -ge 0 ] || [ "$conflict_wait" -ge 5000 ]; }; then
    break
  fi
  sleep 1
done
report "1: $sender $dev entry for 10.77.10.11 is $laptop_mac" "$entry_time" "$entry_wait"
report '2: gate1 offline' "$offline_time" "$((scan_start - conflict_start + offline_wait))"
report '3: gate1 logged address_conflict with laptop MAC' "$conflict_time" "$conflict_wait"

# gate1 keeps scanning while the laptop stays; it may get its path back before the laptop leaves.
printf 'laptop stays on the gates segment for %s s\n' "$hold"
hold_start=$(now_ms)
next_scan=$hold_start
previous_mac=
back_gate=0
back_laptop=0
hold_samples=0
hold_first=$hold_start
hold_last=$hold_start
while [ "$(($(now_ms) - hold_start))" -lt "$((hold * 1000))" ]; do
  neighbour=$(entry)
  now=$(now_ms)
  if [ "$hold_samples" -eq 0 ]; then
    hold_first=$now
  fi
  hold_last=$now
  hold_samples=$((hold_samples + 1))
  if has_mac "$gate_mac"; then
    if [ "$previous_mac" = "$laptop_mac" ]; then
      back_gate=$((back_gate + 1))
    fi
    previous_mac=$gate_mac
  elif has_mac "$laptop_mac"; then
    if [ "$previous_mac" = "$gate_mac" ]; then
      back_laptop=$((back_laptop + 1))
    fi
    previous_mac=$laptop_mac
  else
    previous_mac=
  fi
  if [ "$now" -ge "$next_scan" ]; then
    scan
    next_scan=$((now + 2000))
  fi
  sleep 1
done
sample_interval=0
if [ "$hold_samples" -gt 1 ]; then
  sample_interval=$(((hold_last - hold_first) / (hold_samples - 1)))
fi
printf 'while the laptop stayed: %s %s entry went back to gate1 %s times and back to the laptop %s times ' \
  "$sender" "$dev" "$back_gate" "$back_laptop"
printf '(sampled about every %s s)\n' "$(seconds "$sample_interval")"

$compose exec -T staff-laptop sh -c 'pids=$(pidof arping) || exit 0; kill $pids'
recovery_start=$(now_ms)
neighbour=$(entry)
unplug_mac=$(printf '%s\n' "$neighbour" | awk '
  { for (i = 1; i < NF; i++) if ($i == "lladdr") { print $(i + 1); exit } }')
unplug_owner=unknown
if has_mac "$gate_mac"; then
  unplug_owner=gate1
elif has_mac "$laptop_mac"; then
  unplug_owner='the laptop'
fi
printf 'at unplug: %s %s entry for 10.77.10.11 is %s (%s)\n' \
  "$sender" "$dev" "${unplug_mac:-missing}" "$unplug_owner"
$compose exec -T staff-laptop ip addr del 10.77.10.11/24 dev "$laptop_dev"
laptop_dev=
docker network disconnect "$network" "$laptop"
connected=0
$compose exec -T staff-laptop ip route add 10.77.10.0/24 via 10.77.20.2
route_removed=0
printf 'laptop unplugged; no cache is flushed\n'
next_scan=$recovery_start
recovery_time=-1
if [ "$unplug_mac" = "$gate_mac" ]; then
  recovery_time=0
  printf "4: %s %s entry for 10.77.10.11 was already gate1's MAC at unplug: ok\n" "$sender" "$dev"
else
  while :; do
    now=$(now_ms)
    elapsed=$((now - recovery_start))
    [ "$elapsed" -lt 60000 ] || break
    if [ "$now" -ge "$next_scan" ]; then
      scan
      next_scan=$((now + 2000))
    fi
    neighbour=$(entry)
    elapsed=$(($(now_ms) - recovery_start))
    if [ "$elapsed" -le 60000 ] && has_mac "$gate_mac"; then
      recovery_time=$elapsed
      break
    fi
    sleep 1
  done
  report "4: $sender $dev entry for 10.77.10.11 back to gate1's MAC" "$recovery_time" "$elapsed"
fi

online_time=-1
if [ "$recovery_time" -ge 0 ]; then
  all_logs=$($compose logs --no-log-prefix gate1)
  log_start=$(printf '%s' "$all_logs" | awk 'END { print NR + 0 }')
  scan_online=1
  if printf '%s\n' "$all_logs" | awk '
    /event=hub_link gate=gate1([[:space:]]|$)/ { offline = /state=offline([[:space:]]|$)/ }
    END { exit !offline }'; then
    scan_online=0
  fi
  next_scan_start=$(now_ms)
  scan
  while :; do
    logs=$(new_logs)
    now=$(now_ms)
    elapsed=$((now - recovery_start))
    scan_wait=$((now - next_scan_start))
    if printf '%s\n' "$logs" | grep -Eq 'state=offline([[:space:]]|$)'; then
      break
    fi
    if [ "$scan_wait" -le 3000 ] && printf '%s\n' "$logs" |
        grep -Eq 'event=hub_link gate=gate1 state=online([[:space:]]|$)'; then
      scan_online=1
    fi
    if [ "$scan_wait" -ge 3000 ]; then
      if [ "$scan_online" -eq 1 ]; then
        online_time=$((next_scan_start - recovery_start))
      fi
      break
    fi
    sleep 1
  done
fi
report '5: gate1 online on its next scan' "$online_time" "$elapsed"
neighbour=$(entry)
printf 'after: %s %s entry for 10.77.10.11: %s\n' "$sender" "$dev" "${neighbour:-missing}"
if [ "$failed" -eq 0 ]; then
  printf 'result: all checks passed\n'
else
  printf 'result: %s checks failed\n' "$failed"
  exit 1
fi
