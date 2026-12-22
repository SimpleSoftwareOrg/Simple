#!/usr/bin/env bash
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
launch="$here/../launch"
call="$here/../factory-call"
root="$(mktemp -d "${TMPDIR:-/tmp}/launch-test.XXXXXX")"
group_pids=()
cleanup_root() {
  local pid
  for pid in "${group_pids[@]}"; do
    kill -TERM "$pid" 2> /dev/null || true
  done
  for pid in "${group_pids[@]}"; do
    wait "$pid" 2> /dev/null || true
  done
  rm -rf -- "$root"
}
trap cleanup_root EXIT

fail() {
  echo "launch_test: $*" >&2
  exit 1
}
check() {
  local name="$1" want="$2" have="$3"
  [ "$have" = "$want" ] || fail "$name is \"$have\", not \"$want\""
  echo "launch_test: $name ok"
}
await() {
  local left=400
  until "$@" 2> /dev/null; do
    left=$((left - 1))
    [ "$left" -gt 0 ] || fail "waited too long for: $*"
    sleep 0.05
  done
}
gone() { ! kill -0 "$(cat "$work/$1.pid")" 2> /dev/null; }
run() {
  rm -f "$work/factory.pid" "$work/jui.pid"
  "$launch" --dir "$work/dir" --factory "$work/bin/factory" --jui "$work/bin/jui" --settings "$work/settings" "$@" \
    > "$work/out" 2>&1 &
  runner=$!
  started+=("$runner")
}
ended() {
  code=0
  wait "$runner" || code=$?
}

setup_work() {
  work="$root/$1"
  started=()
  cleanup() {
    local pid file
    for file in "$work/fetch.pid" "$work/fetch.helper.pid"; do
      [ ! -s "$file" ] || kill -KILL "$(cat "$file")" 2> /dev/null || true
    done
    for pid in "${started[@]}"; do kill -KILL "$pid" 2> /dev/null || true; done
  }
  trap cleanup EXIT
  mkdir -p "$work/bin" "$work/toolchains" "$work/gh"
  cp "$here/stand_in" "$work/bin/stand_in"
  for name in docker git factory jui; do ln -s stand_in "$work/bin/$name"; done
  for name in gh curl; do ln -s stand_in "$work/bin/$name"; done
  export PATH="$work/bin:$PATH" STAND_IN="$work"
  printf '%s\n' planted-model-key-0123456789 > "$work/key"
  chmod 600 "$work/key"
  digest="sha256:$(printf 'a%.0s' {1..64})"
  cat > "$work/settings" <<SETTINGS
FACTORY_AGENT_IMAGE=factory-run@$digest
FACTORY_MODEL_KEY_FILE=$work/key
FACTORY_SCAN_FILE=$work/bin/stand_in
FACTORY_TOOLCHAINS=$work/toolchains
FACTORY_GH_CONFIG_DIR=$work/gh
FACTORY_JUI_URL=https://example.invalid/jui a b "quoted" \$(touch $work/injected)
FACTORY_GATE_URL=https://example.invalid/gate
SETTINGS
}

run_main() {
  setup_work main
  run
  await test -s "$work/jui.pid"
  check "the directory mode" 700 "$(stat -c %a "$work/dir")"
  check "the credentials mode" 600 "$(stat -c %a "$work/dir/credentials")"
  check "the socket mode" 600 "$(stat -c %a "$work/dir/ui.sock")"
  check "the window connects to the socket" "--connect unix:$work/dir/ui.sock" "$(cat "$work/jui.words")"
  check "the URL is text" "FACTORY_JUI_URL=https://example.invalid/jui a b \"quoted\" \$(touch $work/injected)" \
    "$(grep '^FACTORY_JUI_URL=' "$work/dir/credentials")"
  [ ! -e "$work/injected" ] || fail "a setting was run as a command"
  second=0
  "$launch" --dir "$work/dir" --factory "$work/bin/factory" --settings "$work/settings" --no-window > "$work/second" 2>&1 || second=$?
  check "a second launch is refused" 2 "$second"
  grep -q 'another launch' "$work/second" || fail "the refusal does not say why"

  printf '%s\n' '{"jsonrpc":"2.0","id":1,"result":{"content":[{"type":"text","text":"two runs"}],"isError":false}}' > "$work/answer"
  check "factory-call prints the text" "two runs" "$("$call" --dir "$work/dir" status '{"issue":7}')"
  token="$(sed -n 's/^ACCESS_LOCAL_TOKEN=//p' "$work/dir/credentials")"
  grep -q "Cf-Access-Jwt-Assertion: $token" "$work/curl.config" || fail "the token is not in curl's config"
  if grep -q "$token" "$work/curl.words"; then fail "the token is in curl's arguments"; fi
  grep -q '"name":"factory","arguments":{"action":"status","issue":7}' "$work/curl.words" || fail "the body is not the call"
  printf '%s\n' '{"jsonrpc":"2.0","id":1,"result":{"content":[{"type":"text","text":"refused"}],"isError":true}}' > "$work/answer"
  check "a tool error exits 1" 1 "$(set +e; "$call" --dir "$work/dir" add > /dev/null 2>&1; echo $?)"
  rm "$work/answer"
  check "no answer exits 2" 2 "$(set +e; "$call" --dir "$work/dir" status > /dev/null 2>&1; echo $?)"

  kill -TERM "$(cat "$work/jui.pid")"
  ended
  check "a closed window ends the factory with 0" 0 "$code"
  gone factory || fail "the factory is still running"
  for secret in "$token" planted-model-key; do
    if grep -r -q "$secret" "$work/out" "$work/dir/factory.log"; then fail "a secret was printed"; fi
  done
  echo "launch_test: no secret in the output ok"

  run
  await test -s "$work/jui.pid"
  check "the token is kept" "$token" "$(sed -n 's/^ACCESS_LOCAL_TOKEN=//p' "$work/dir/credentials")"
  kill -TERM "$runner"
  ended
  check "SIGTERM ends the launcher with the factory's code" 0 "$code"
  gone factory || fail "the factory is still running"
  gone jui || fail "the window is still running"
}

run_factory_ends() {
  setup_work factory_ends
  run
  await test -s "$work/jui.pid"
  kill -TERM "$(cat "$work/factory.pid")"
  ended
  check "a factory that ends first is an error" 1 "$code"
  gone jui || fail "the window is still running"
}

run_checks() {
  setup_work checks
  export STAND_IN_FACTORY=dies
  run
  ended
  check "a factory that dies before its socket is an error" 1 "$code"
  grep -q 'ended before' "$work/out" || fail "it does not say that the factory ended"
  grep -q 'stand-in factory: broken' "$work/out" || fail "the log's last lines are not shown"
  unset STAND_IN_FACTORY

  for bad_limit in 0 -5 abc; do
    bad=0
    "$launch" --dir "$work/dir" --factory "$work/bin/factory" --settings "$work/settings" --no-window \
      --fetch-timeout "$bad_limit" > "$work/bad" 2>&1 || bad=$?
    check "bad fetch-timeout ($bad_limit) is refused" 2 "$bad"
  done

  printf '%s\n' 'not a program' > "$work/plain_scan"
  sed "s|^FACTORY_SCAN_FILE=.*|FACTORY_SCAN_FILE=$work/plain_scan|" "$work/settings" > "$work/settings.plain"
  bad=0
  timeout 5 "$launch" --dir "$work/dir" --factory "$work/bin/factory" --settings "$work/settings.plain" --no-window \
    > "$work/bad" 2>&1 || bad=$?
  check "a scan program that cannot be run is refused" 2 "$bad"
  grep -q 'no factory-scan program at the FACTORY_SCAN_FILE path' "$work/bad" || fail "the refusal does not name the scan program"

  : > "$work/settings"
  rm -rf "$work/dir"
  run
  ended
  check "missing settings are refused" 2 "$code"
  for name in FACTORY_AGENT_IMAGE FACTORY_MODEL_KEY_FILE FACTORY_SCAN_FILE FACTORY_TOOLCHAINS FACTORY_GH_CONFIG_DIR FACTORY_JUI_URL FACTORY_GATE_URL; do
    grep -q "$name is missing" "$work/out" || fail "$name is not named"
  done
}

run_fetch_hang() {
  setup_work fetch_hang
  mkdir -p "$work/dir/work/mirror" "$work/dir/work/gate-mirror"
  export STAND_IN_FETCH=hang STAND_IN_FETCH_LOCK_FD=1
  run --refresh 1 --fetch-timeout 1
  await test -s "$work/jui.pid"
  grep -q 'took longer than 1 s' "$work/out" || fail "the warning does not name the fetch timeout"
  [ ! -e "$work/fetch.held_lock" ] || fail "a fetch child inherited lock descriptor 9"
  gone fetch || fail "the hung fetch is still running"
  gone fetch.helper || fail "the hung fetch's helper is still running"
  await bash -c "[ \"\$(cat '$work/fetch.count' 2>/dev/null || echo 0)\" -ge 3 ]"
  kill -TERM "$runner"
  ended
  echo "launch_test: hung fetch timed out and refreshed ok"
}

run_fetch_hang_startup() {
  setup_work fetch_startup
  mkdir -p "$work/dir/work/mirror" "$work/dir/work/gate-mirror"
  export STAND_IN_FETCH=hang_always STAND_IN_FETCH_LOCK_FD=1
  run --refresh 1 --fetch-timeout 30
  await test -s "$work/fetch.helper.pid"
  kill -TERM "$runner"
  ended
  gone fetch || fail "the startup fetch is still running after SIGTERM"
  gone fetch.helper || fail "the startup fetch's helper is still running after SIGTERM"
  [ ! -e "$work/fetch.held_lock" ] || fail "a fetch child inherited lock descriptor 9"
  echo "launch_test: stop during startup fetch ok"
}

run_fetch_hang_refresh() {
  setup_work fetch_refresh
  mkdir -p "$work/dir/work/mirror" "$work/dir/work/gate-mirror"
  export STAND_IN_FETCH=hang_after_two STAND_IN_FETCH_LOCK_FD=1
  run --refresh 1 --fetch-timeout 30
  await test -s "$work/jui.pid"
  await test -s "$work/fetch.helper.pid"
  kill -TERM "$runner"
  ended
  gone fetch || fail "the refresh fetch is still running after SIGTERM"
  gone fetch.helper || fail "the refresh fetch's helper is still running after SIGTERM"
  echo "launch_test: stop during refresh fetch ok"
}

groups=(run_main run_factory_ends run_checks run_fetch_hang run_fetch_hang_startup run_fetch_hang_refresh)
for group in "${groups[@]}"; do
  ( "$group" ) > "$root/$group.out" 2> "$root/$group.err" &
  group_pids+=("$!")
done

failed=0
for index in "${!groups[@]}"; do
  group="${groups[$index]}"
  pid="${group_pids[$index]}"
  status=0
  wait "$pid" || status=$?
  cat "$root/$group.out"
  cat "$root/$group.err" >&2
  [ "$status" = 0 ] || failed=1
done
group_pids=()
[ "$failed" = 0 ] || exit 1
echo "launch_test: ok"
