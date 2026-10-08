#!/bin/sh
set -eu
export LC_ALL=C
root=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
test_dir=$(mktemp -d "${TMPDIR:-/tmp}/uplink-watch.XXXXXX")
trap 'rm -rf "$test_dir"' 0
trap 'exit 1' HUP INT TERM
export UPLINK_TEST_DIR="$test_dir"
export PATH="$test_dir:$PATH"
export GATEPOST_UPLINK_PROBE=uplink-test-ping
export GATEPOST_UPLINK_INTERVAL_MS=0
export GATEPOST_UPLINK_MAX_PROBES=10
unset GATEPOST_UPLINK_FAILURES GATEPOST_UPLINK_SUCCESSES
printf '%s\n' 1 0 1 1 1 0 0 0 0 0 >"$test_dir/results"
printf '0\n' >"$test_dir/index"
: >"$test_dir/trace"

cat >"$test_dir/ip" <<'SH'
#!/bin/sh
set -eu
printf 'ip %s\n' "$*" >>"$UPLINK_TEST_DIR/trace"
case "$*" in
  '-4 rule show') printf '130: from all fwmark 0x30 lookup 130\n' ;;
  'route replace 10.77.30.0/24 via 10.77.20.2 table 130') ;;
  'route del 10.77.30.0/24 via 10.77.20.2 metric 100') ;;
  'route add 10.77.30.0/24 via 10.77.20.2 metric 100') ;;
  *) exit 2 ;;
esac
SH
cat >"$test_dir/uplink-test-ping" <<'SH'
#!/bin/sh
set -eu
index=$(cat "$UPLINK_TEST_DIR/index")
index=$((index + 1))
printf '%s\n' "$index" >"$UPLINK_TEST_DIR/index"
result=$(sed -n "${index}p" "$UPLINK_TEST_DIR/results")
printf 'probe %s result=%s args=%s\n' "$index" "$result" "$*" >>"$UPLINK_TEST_DIR/trace"
case "$result" in 0|1|2) exit "$result" ;; *) exit 2 ;; esac
SH
chmod +x "$test_dir/ip" "$test_dir/uplink-test-ping"

run_watcher() {
  printf '0\n' >"$test_dir/index"
  : >"$test_dir/trace"
  status=0
  env "$@" sh "$root/lab/uplink-watch.sh" >>"$test_dir/trace" 2>&1 || status=$?
}

read_events() {
  awk '
  $1 == "probe" { check = $2 }
  $1 == "ip" && $2 == "route" && $3 == "del" { print check, "route", "4g" }
  $1 == "ip" && $2 == "route" && $3 == "add" { print check, "route", "fibre" }
  $3 == "event=uplink" && check > 0 {
    if ($4 == "state=4g") print check, "log", "4g"
    if ($4 == "state=fibre") print check, "log", "fibre"
  }
  ' "$test_dir/trace" >"$test_dir/events"
}

run_watcher
read_events

failed=0
assert_equal() {
  if [ "$2" = "$3" ]; then
    printf 'ok: %s\n' "$1"
  else
    printf 'FAIL: %s (expected [%s], got [%s])\n' "$1" "$2" "$3"
    failed=$((failed + 1))
  fi
}

events_at() {
  awk -v first="$1" -v last="$2" '
    $1 >= first && $1 <= last { printf "%s:%s:%s ", $1, $2, $3 }
  ' "$test_dir/events"
}

switch_at() {
  awk -v kind="$1" -v state="$2" '
    $2 == kind && $3 == state { printf "%s ", $1 }
  ' "$test_dir/events"
}

assert_equal 'watcher exits successfully' 0 "$status"
assert_equal 'exactly ten checks run' 10 "$(cat "$test_dir/index")"
assert_equal 'no switch after the first failure' '' "$(events_at 1 1)"
assert_equal 'no switch after the lone success' '' "$(events_at 2 2)"
assert_equal 'no switch during the next two failures' '' "$(events_at 3 4)"
assert_equal '4G route deletion at check 5 only' '5 ' "$(switch_at route 4g)"
assert_equal 'state=4g log at check 5 only' '5 ' "$(switch_at log 4g)"
assert_equal 'no return during the first four successes' '' "$(events_at 6 9)"
assert_equal 'fibre route restoration at check 10 only' '10 ' "$(switch_at route fibre)"
assert_equal 'state=fibre log at check 10 only' '10 ' "$(switch_at log fibre)"
assert_equal 'exactly two route switches' 2 "$(awk '$2 == "route" { n++ } END { print n+0 }' \
  "$test_dir/events")"
assert_equal 'exactly two logged switches' 2 "$(awk '$2 == "log" { n++ } END { print n+0 }' \
  "$test_dir/events")"
assert_equal 'startup logs the actual defaults and zero interval' 1 "$(awk '
  /state=fibre failures_to_switch=3 successes_to_return=5 interval_ms=0$/ { n++ }
  END { print n+0 }' "$test_dir/trace")"
assert_equal 'switch logs carry the triggering streaks' '1 1' "$(awk '
  /state=4g .* failures=3$/ { down++ }
  /state=fibre successes=5$/ { up++ }
  END { print down+0, up+0 }' "$test_dir/trace")"

invalid_failures=0
for setting in \
  'GATEPOST_UPLINK_PROBE=' 'GATEPOST_UPLINK_PROBE=/missing/uplink-test-ping' \
  'GATEPOST_UPLINK_INTERVAL_MS=' 'GATEPOST_UPLINK_INTERVAL_MS=-1' \
  'GATEPOST_UPLINK_INTERVAL_MS=1.5' 'GATEPOST_UPLINK_INTERVAL_MS=abc' \
  'GATEPOST_UPLINK_MAX_PROBES=' 'GATEPOST_UPLINK_MAX_PROBES=0' \
  'GATEPOST_UPLINK_MAX_PROBES=-1' 'GATEPOST_UPLINK_MAX_PROBES=1.5' \
  'GATEPOST_UPLINK_MAX_PROBES=abc' 'GATEPOST_UPLINK_FAILURES=' \
  'GATEPOST_UPLINK_FAILURES=0' 'GATEPOST_UPLINK_FAILURES=-1' \
  'GATEPOST_UPLINK_FAILURES=1.5' 'GATEPOST_UPLINK_FAILURES=abc' \
  'GATEPOST_UPLINK_SUCCESSES=' 'GATEPOST_UPLINK_SUCCESSES=0' \
  'GATEPOST_UPLINK_SUCCESSES=-1' 'GATEPOST_UPLINK_SUCCESSES=1.5' \
  'GATEPOST_UPLINK_SUCCESSES=abc'; do
  run_watcher "$setting"
  if [ "$status" -eq 0 ]; then
    printf 'FAIL: accepted %s\n' "$setting"
    invalid_failures=$((invalid_failures + 1))
  fi
  if ! awk '
    /level=ERROR event=uplink state=error/ { errors++ }
    $1 == "ip" || $1 == "probe" { calls++ }
    END { exit errors != 1 || calls != 0 }' "$test_dir/trace"; then
    printf 'FAIL: %s must log one ERROR before any command runs\n' "$setting"
    invalid_failures=$((invalid_failures + 1))
  fi
done
assert_equal 'invalid settings fail once before changing routes' 0 "$invalid_failures"

printf '%s\n' 1 1 0 1 0 0 0 >"$test_dir/results"
run_watcher GATEPOST_UPLINK_FAILURES=02 GATEPOST_UPLINK_SUCCESSES=03 \
  GATEPOST_UPLINK_INTERVAL_MS=00 GATEPOST_UPLINK_MAX_PROBES=07
read_events
assert_equal 'custom thresholds exit successfully' 0 "$status"
assert_equal 'custom thresholds are logged as decimal values' 1 "$(awk '
  /state=fibre failures_to_switch=2 successes_to_return=3 interval_ms=0$/ { n++ }
  END { print n+0 }' "$test_dir/trace")"
assert_equal 'custom failure threshold switches at check 2' \
  '2:route:4g 2:log:4g ' "$(events_at 1 4)"
assert_equal 'a failure resets the success streak before check 7' \
  '7:route:fibre 7:log:fibre ' "$(events_at 5 7)"

printf '%s\n' 1 1 1 2 >"$test_dir/results"
run_watcher GATEPOST_UPLINK_MAX_PROBES=4
read_events
assert_equal 'a command error exits with its status' 2 "$status"
assert_equal 'a command error logs one ERROR with status 2' '1 1' "$(awk '
  /level=ERROR event=uplink state=error/ { errors++ }
  /reason=probe_failed status=2$/ { statuses++ }
  END { print errors+0, statuses+0 }' "$test_dir/trace")"
assert_equal 'an error after the 4G switch leaves that route in place' \
  '3:route:4g 3:log:4g ' "$(events_at 1 4)"
printf 'result: %s assertions failed\n' "$failed"
if [ "$failed" -ne 0 ]; then exit 1; fi
