#!/usr/bin/env bash
# tools/facts_rules/links.sh: does policy.toml name exactly the targets that depend on a library of others? A test needs no line. This is the rule
# third-party-not-permitted of check.sh, read from the build files alone, so that a pull request hears of a missing line and not main hours later.
# Exit 0: green; 1: a line is missing, or nobody needs it; 2: Buck2 or the policy gives no answer.
set -euo pipefail
export LC_ALL=C
here="$(cd "$(dirname "$0")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
cd "$here/../.."
GIT_DIR=/nonexistent-for-buck2-identity "${BUCK2:-gate/tools/buck2}" uquery --config-file .github/ci/local.buckconfig --json \
  --output-attribute '^(kind|facts_deps)$' 'kind("^c_facts$", //...)' > "$work/targets" 2> "$work/err" ||
  { echo "links: Buck2 cannot name the targets"; tail -n 20 "$work/err"; exit 2; }
jq -r 'if length == 0 then error("no target") else to_entries[] end | select(.value.kind != "c_test")
  | (.key | sub("^simple"; "") | sub("_facts$"; "")) as $target
  | .value.facts_deps[] | select(test("^(gate|root)//third_party/")) | "\($target)\t\(sub("^root"; "gate"))"' "$work/targets" | sort -u > "$work/used" ||
  { echo "links: Buck2 named no targets"; exit 2; }
awk '
  /^\[module\."[^"]+"\]$/ { target = $0; sub(/^\[module\."/, "", target); sub(/"\]$/, "", target); next }
  /^\[/ { target = ""; next }
  /^third_party = \[/ && target != "" {
    line = $0; sub(/\].*/, "", line)
    while (match(line, /"[^"]+"/)) { print target "\t" substr(line, RSTART + 1, RLENGTH - 2); line = substr(line, RSTART + RLENGTH) }
  }' "$here/policy.toml" | sort > "$work/named"
# The same file could switch rules off, so a line has one of these shapes or the policy is red. In [global] stand only the list of what nobody may call
# and the gate's own test library; below a module only `exports = []` and the libraries that it may use, each with a comment behind it or none.
awk '
  function other() { print "line " NR ": " $0 }
  { line = $0; sub(/^ +/, "", line) }
  line ~ /^(#|$)/ { next }
  listed { if ($0 == "]") listed = 0; else if ($0 !~ /^    "[a-z0-9_]+"(, "[a-z0-9_]+")*,( +#.*)?$/) other(); next }
  $0 == "[global]" { if (NR > 1 && (global || target)) other(); global = 1; next }
  /^\[module\."[^"]+"\]$/ { global = 0; target = 1; next }
  global && $0 == "deny = [" { listed = 1; next }
  global && /^trusted = \["gate\/\/ctest:ctest"\]( +#.*)?$/ { next }
  !global && target && /^(exports = \[\]|third_party = \["[^"]+"(, "[^"]+")*\])( +#.*)?$/ { next }
  { other() }' "$here/policy.toml" > "$work/other"
if [ -s "$work/other" ]; then sed 's/^/FAIL policy.toml holds permissions for libraries of others and nothing that switches a rule off: /' "$work/other"; exit 1; fi
[ -s "$work/named" ] || { echo "links: policy.toml names nobody"; exit 2; }
comm -23 "$work/used" "$work/named" | sed 's/$/\tno line in tools\/facts_rules\/policy.toml permits it: call the module that has one, or add a line with the reason/' > "$work/bad"
comm -13 "$work/used" "$work/named" | sed 's/$/\tnobody needs this line of tools\/facts_rules\/policy.toml: take it out/' >> "$work/bad"
if [ -s "$work/bad" ]; then sed 's/^/FAIL third-party-not-permitted\t/' "$work/bad"; exit 1; fi
echo "links: $(wc -l < "$work/named") permissions, each of them used, and nobody else uses a library of others"
