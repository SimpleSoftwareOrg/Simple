#!/usr/bin/env bash
# Tests of the patterns in leaks.toml with made-up logins, without gitleaks.   bash apps/factory/leaks/tests/rules_test.sh
set -uo pipefail
export LC_ALL=C.UTF-8
leaks=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
passed=0 failed=0
bad() { echo "FAIL: $1" >&2; failed=$((failed + 1)); }
of() { # of RULE KEY: the words of this key of the rule
  awk -v id="$1" -v key="$2" '$0 == "[[rules]]" { mine = 0 } $0 == "id = \"" id "\"" { mine = 1 } mine && index($0, key " = ") == 1 { print substr($0, length(key) + 4) }' "$leaks/leaks.toml"
}
finds() { # finds yes|no RULE TEXT
  local pattern have=no code=0
  pattern=$(of "$2" regex)
  [[ "$pattern" == "'''"?*"'''" ]] || { bad "the rule $2 has no pattern"; return; }
  pattern=${pattern#"'''"}
  printf '%s' "$3" | grep -qzP -- "${pattern%"'''"}" || code=$?
  [ "$code" -le 1 ] || { bad "the pattern of $2 cannot be read"; return; }
  [ "$code" = 1 ] || have=yes
  if [ "$have" = "$1" ]; then passed=$((passed + 1)); else bad "$2 finds '$3': $have, not $1"; fi
}
numbers() { printf '%s' "$1" | od -An -v -tu1 -w1 | tr -d ' ' | paste -sd ','; } # the bytes of a text as numbers
made_up=made-up_for-the-test_0123456789
while read -r rule start; do
  finds yes "$rule" "say $start$made_up here"
  finds no "$rule" "say $start and no more"
  finds no "$rule" "say $made_up here"
  if [[ "$(of "$rule" keywords)" == *"\"$start\""* ]]; then passed=$((passed + 1)); else bad "$rule has not the keyword $start"; fi
done << 'STARTS'
google-access-token ya29.
google-refresh-token 1//0
anthropic-token sk-ant-
STARTS
for start in ya29. 1//0 sk-ant- eyJ; do
  bytes=$(numbers "$start$made_up$made_up")
  finds yes token-as-numbers "[$bytes]"
  finds yes token-as-numbers "${bytes//,/$',\n  '}"
done
finds no token-as-numbers "$(numbers "$made_up$made_up")"
finds yes signed-identity "eyJmade-up-head-0123456789.eyJmade-up-body-0123456789.made-up-sign-0123456789"
known=$(sed -n '/^self_test() {/,/^}/p' "$leaks/factory-scan" | grep -oE '"x [^ "$]+"' | tr -d '"' | grep -cP -- "$(of anthropic-token regex | tr -d "'")")
if [ "$known" = 1 ]; then passed=$((passed + 1)); else bad "the self test of factory-scan looks for $known logins of Claude, not 1"; fi
echo "rules_test: $passed passed, $failed failed"
[ "$failed" = 0 ]
