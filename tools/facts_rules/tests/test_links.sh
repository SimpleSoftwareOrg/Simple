#!/usr/bin/env bash
# tools/facts_rules/tests/test_links.sh: what links.sh calls green and red, with a made-up policy and a stand-in for Buck2.
# reads: tools/facts_rules/links.sh
set -euo pipefail
export LC_ALL=C
here="$(cd "$(dirname "$0")" && pwd)"
work="$(mktemp -d "${TMPDIR:-/tmp}/links.XXXXXX")"
trap 'rm -rf -- "$work"' EXIT
passed=0 failed=0
mkdir -p "$work/tools/facts_rules"
cp "$here/../links.sh" "$work/tools/facts_rules/"
# shellcheck disable=SC2016 # the stand-in reads its own folder
printf '#!/bin/sh\ncat "%s/answer"; exit "$(cat "%s/code")"\n' "$work" "$work" > "$work/buck2"
chmod +x "$work/buck2"
target() { printf '"simple//%s_facts":{"kind":"%s","facts_deps":[%s]}' "$1" "$2" "$3"; }
tls='"root//third_party/mbedtls:mbedtls"' peer='"gate//third_party/tls_peer:tls_peer"'
ends() { # ends NAME CODE WORDS TARGETS POLICY [BUCK2-CODE]
  local said have=0
  echo "{$4}" > "$work/answer"; echo "${6:-0}" > "$work/code"
  printf '[global]\ndeny = [\n    "malloc", "free",  # arenas\n]\ntrusted = ["gate//ctest:ctest"]  # the gate itself\n\n%b' "$5" > "$work/tools/facts_rules/policy.toml"
  said="$(BUCK2="$work/buck2" "$work/tools/facts_rules/links.sh" 2>&1)" || have=$?
  if [ "$have" = "$2" ] && [[ "$said" == *"$3"* ]]; then passed=$((passed + 1)); else failed=$((failed + 1)); printf 'test_links: %s: want %s and "%s", have %s: %s\n' "$1" "$2" "$3" "$have" "$said"; fi
}
line='[module."//a:x"]\nexports = []\nthird_party = ["gate//third_party/mbedtls:mbedtls"]  # takes sums\n'
both='[module."//a:x"]\nthird_party = ["gate//third_party/mbedtls:mbedtls", "gate//third_party/tls_peer:tls_peer"]\n'
uses="$(target a:x c_library "\"simple//a:y\",$tls")"
ends "a library with its line" 0 '1 permissions' "$uses" "$line"
ends "a test needs none" 0 '1 permissions' "$uses,$(target a:x_test c_test "$tls")" "$line"
ends "two libraries in a line" 0 '2 permissions' "$(target a:x c_binary "$tls,$peer")" "$both"
ends "a library without a line" 1 $'//a:z\tgate//third_party/mbedtls:mbedtls\tno line' "$uses,$(target a:z c_library "$tls")" "$line"
ends "a second library that the line does not name" 1 $'//a:x\tgate//third_party/tls_peer:tls_peer\tno line' "$(target a:x c_library "$tls,$peer")" "$line"
ends "a line that nobody needs" 1 'nobody needs this line' "$uses" "$line"'[module."//a:w"]\nthird_party = ["gate//third_party/mbedtls:mbedtls"]\n'
for other in 'allow_extensions = ["aligned"]' 'trusted = ["//a:x"]' '[other]' '"third_party" = []' ' allow_extensions = ["aligned"]' 'exports = ["x"]' \
  'exports = [] allow_extensions = ["aligned"]' 'third_party = [] # ]' 'deny = [' 'trusted = ["gate//ctest:ctest"]' '[global]' '[[module]]' "[module.'//a:x']"; do
  ends "a policy that says $other" 1 'switches a rule off' "$uses" "$line$other\n"
done
for other in 'deny = []' 'trusted = ["//a:x"]' 'allow = ["malloc"]' 'deny = [\n    "malloc"]' 'deny = [\n]\nallow_extensions = ["aligned"]'; do
  ends "a policy that begins with $other" 1 'switches a rule off' "$uses" "$other\n$line"
done
ends "a policy without a line" 2 'names nobody' "$uses" ''
ends "Buck2 names nothing" 2 'named no targets' '' "$line"
ends "Buck2 fails" 2 'cannot name' "$uses" "$line" 3
echo "test_links: $passed passed, $failed failed"
[ "$failed" = 0 ]
