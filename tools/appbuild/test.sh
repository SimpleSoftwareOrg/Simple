#!/usr/bin/env bash
# tools/appbuild/test.sh: self-contained tests for tools/appbuild/build.sh using a stand-in buck2.
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
build_sh="$script_dir/build.sh"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

fake_bin="$tmp/fake-buck2"
fake_out="$tmp/fake-out"
mkdir -p "$fake_out"
printf 'alpha-bytes\n' > "$fake_out/alpha"
printf 'beta-bytes\n' > "$fake_out/beta"

cat > "$fake_bin" <<'EOF'
#!/usr/bin/env bash
set -euo pipefail
sub="${1:-}"
shift || true
case "$sub" in
  kill)
    echo "kill" >> "$FAKE_LOG"
    exit 0
    ;;
  build)
    echo "build $*" >> "$FAKE_LOG"
    for arg in "$@"; do
      case "$arg" in
        simple//*)
          if [ "$arg" = "${FAKE_OMIT:-}" ] || [ "$arg" = "${FAKE_FAIL:-}" ]; then
            continue
          fi
          name="${arg##*:}"
          printf '%s %s/%s\n' "$arg" "$FAKE_OUT" "$name"
          ;;
      esac
    done
    if [ -n "${FAKE_FAIL:-}" ]; then
      echo "fake: Action failed for $FAKE_FAIL" >&2
      exit "${FAKE_FAIL_EXIT:-3}"
    fi
    exit 0
    ;;
  *)
    echo "fake: unexpected subcommand $sub" >&2
    exit 2
    ;;
esac
EOF
chmod +x "$fake_bin"

failures=0

run_case() {
  local label="$1"
  shift
  if "$@"; then
    echo "pass: $label"
  else
    echo "fail: $label"
    failures=$((failures + 1))
  fi
}

case_good() {
  local list="$tmp/good.txt"
  local out="$tmp/out-good"
  local log="$tmp/log-good"
  cat > "$list" <<'EOF'
# comment line

simple//apps/one:alpha
simple//apps/two:beta  # trailing comment
EOF
  local stdout
  stdout="$(APPBUILD_BUCK2="$fake_bin" FAKE_OUT="$fake_out" FAKE_LOG="$log" "$build_sh" "$out" "$list")" || return 1
  [ -f "$out/alpha" ] && [ -f "$out/beta" ] || return 1
  [ -f "$out/alpha.sha256" ] && [ -f "$out/beta.sha256" ] || return 1
  [ ! -e "$out/.listing" ] || return 1
  (cd "$out" && sha256sum -c alpha.sha256 beta.sha256 >/dev/null) || return 1
  grep -q '^build --config-file .github/ci/local.buckconfig --target-platforms toolchains//:linux_release --console simple --keep-going --show-full-output simple//apps/one:alpha simple//apps/two:beta$' "$log" || return 1
  grep -q '^kill$' "$log" || return 1
  printf '%s\n' "$stdout" | grep -q '  alpha$' || return 1
  printf '%s\n' "$stdout" | grep -q '  beta$' || return 1
}

case_empty() {
  local list="$tmp/empty.txt"
  local out="$tmp/out-empty"
  local log="$tmp/log-empty"
  cat > "$list" <<'EOF'
# only comments

   # indented comment
EOF
  local stderr
  if stderr="$(APPBUILD_BUCK2="$fake_bin" FAKE_OUT="$fake_out" FAKE_LOG="$log" "$build_sh" "$out" "$list" 2>&1 >/dev/null)"; then
    return 1
  fi
  [ ! -e "$log" ] || return 1
  printf '%s\n' "$stderr" | grep -q 'no targets'
}

case_duplicate_name() {
  local list="$tmp/dup-name.txt"
  local out="$tmp/out-dup-name"
  local log="$tmp/log-dup-name"
  cat > "$list" <<'EOF'
simple//apps/one:alpha
simple//apps/two:alpha
EOF
  local stderr
  if stderr="$(APPBUILD_BUCK2="$fake_bin" FAKE_OUT="$fake_out" FAKE_LOG="$log" "$build_sh" "$out" "$list" 2>&1 >/dev/null)"; then
    return 1
  fi
  [ ! -e "$log" ] || return 1
  printf '%s\n' "$stderr" | grep -q "duplicate name 'alpha'"
}

case_duplicate_target() {
  local list="$tmp/dup-target.txt"
  local out="$tmp/out-dup-target"
  local log="$tmp/log-dup-target"
  cat > "$list" <<'EOF'
simple//apps/one:alpha
simple//apps/one:alpha
EOF
  local stderr
  if stderr="$(APPBUILD_BUCK2="$fake_bin" FAKE_OUT="$fake_out" FAKE_LOG="$log" "$build_sh" "$out" "$list" 2>&1 >/dev/null)"; then
    return 1
  fi
  [ ! -e "$log" ] || return 1
  printf '%s\n' "$stderr" | grep -q 'duplicate target: simple//apps/one:alpha'
}

case_build_fail() {
  local list="$tmp/fail.txt"
  local out="$tmp/out-fail"
  local log="$tmp/log-fail"
  cat > "$list" <<'EOF'
simple//apps/one:alpha
simple//apps/two:beta
EOF
  local stderr rc=0
  stderr="$(APPBUILD_BUCK2="$fake_bin" FAKE_OUT="$fake_out" FAKE_LOG="$log" FAKE_FAIL="simple//apps/two:beta" FAKE_FAIL_EXIT=3 "$build_sh" "$out" "$list" 2>&1 >/dev/null)" || rc=$?
  [ "$rc" -eq 1 ] || return 1
  grep -q '^kill$' "$log" || return 1
  [ ! -e "$out/.listing" ] || return 1
  printf '%s\n' "$stderr" | grep -qx 'appbuild: failed: simple//apps/two:beta' || return 1
  if printf '%s\n' "$stderr" | grep -q 'simple//apps/one:alpha'; then
    return 1
  fi
}

case_stale_removed() {
  local list="$tmp/stale.txt"
  local out="$tmp/out-stale"
  local log="$tmp/log-stale"
  mkdir -p "$out"
  printf 'old-alpha\n' > "$out/alpha"
  printf 'old-alpha-sha\n' > "$out/alpha.sha256"
  printf 'old-beta\n' > "$out/beta"
  printf 'old-beta-sha\n' > "$out/beta.sha256"
  cat > "$list" <<'EOF'
simple//apps/one:alpha
simple//apps/two:beta
EOF
  local rc=0
  APPBUILD_BUCK2="$fake_bin" FAKE_OUT="$fake_out" FAKE_LOG="$log" FAKE_FAIL="simple//apps/two:beta" "$build_sh" "$out" "$list" >/dev/null 2>&1 || rc=$?
  [ "$rc" -eq 1 ] || return 1
  [ ! -e "$out/alpha" ] && [ ! -e "$out/alpha.sha256" ] && [ ! -e "$out/beta" ] && [ ! -e "$out/beta.sha256" ]
}

case_usage() {
  local rc=0
  "$build_sh" >/dev/null 2>&1 || rc=$?
  [ "$rc" -eq 2 ]
}

case_missing_output() {
  local list="$tmp/missing.txt"
  local out="$tmp/out-missing"
  local log="$tmp/log-missing"
  cat > "$list" <<'EOF'
simple//apps/one:alpha
simple//apps/two:beta
EOF
  local stderr
  if stderr="$(APPBUILD_BUCK2="$fake_bin" FAKE_OUT="$fake_out" FAKE_LOG="$log" FAKE_OMIT="simple//apps/two:beta" "$build_sh" "$out" "$list" 2>&1 >/dev/null)"; then
    return 1
  fi
  grep -q '^kill$' "$log" || return 1
  [ ! -e "$out/.listing" ] || return 1
  printf '%s\n' "$stderr" | grep -q 'no output for simple//apps/two:beta'
}

run_case "good list" case_good
run_case "empty list" case_empty
run_case "duplicate name" case_duplicate_name
run_case "duplicate target" case_duplicate_target
run_case "build failure" case_build_fail
run_case "stale binaries removed on failure" case_stale_removed
run_case "wrong usage exit code" case_usage
run_case "missing output in listing" case_missing_output

if [ "$failures" -ne 0 ]; then
  exit 1
fi
