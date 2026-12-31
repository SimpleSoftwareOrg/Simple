#!/usr/bin/env bash
# The checks of the repository itself, run before every merge (plan/wave5/runtime.md section 7), on the git work tree around the current directory:
#   evborders.sh    who may depend on whom, and what stands in the glue files of a module
#   house.sh        a new C file has its place, and every struct and union typedef its tag; against <base-rev>
#   evshape.sh      the boundary of an application in a file
#   debtcheck.sh    the ratchet of the gate's old findings, with the limits and the rules of the house; against <base-rev>
#   evlock.sh       the lock files of the event catalogs: their form, that they fit, and that they only grow since <base-rev>
# Every check runs, all at the same time (they only read the work tree); what each printed comes in that order. The script exits non-zero when any of
# them found something or failed. A second word divides the five for two jobs of the CI: `debt` the two that need the compiler and the gate's own
# programs, `rest` the others.
# Before them: no tracked file, in any folder, that Buck2 reads by itself beside BUCK, .buckconfig and .buckroot. A line in one would change
# the build or a rule of the gate where nobody looks. The names are those the gate forbids in a product (gate/docs/product-checks.md, forbidden-file)
# but for *.bzl and *.bxl, which Buck2 reads only when a BUCK file or a person names them. No .gitattributes either, which git itself reads,
# and no link: both show a reader of the change other bytes than the build sees.
set -u

part="${2-all}"
case "$#$part" in 1all | 2debt | 2rest) ;; *) part="" ;; esac
if [ -z "${1:-}" ] || [ -z "$part" ]; then
    echo "usage: tools/wave5-check.sh <base-rev> [debt|rest]" >&2
    exit 2
fi
base="$1"
tools="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)" || exit 2
root="$(git rev-parse --show-toplevel)" || { echo "wave5-check: not inside a git work tree" >&2; exit 2; }

tracked="$(git -C "$root" ls-files -z | tr '\0' '\n'; exit "${PIPESTATUS[0]}")" || { echo "wave5-check: git cannot list the files" >&2; exit 2; }
second="$(printf '%s\n' "$tracked" | LC_ALL=C grep -E '(^|/)(BUCK\.[^/]*|BUCK_TREE(\.[^/]*)?|TARGETS(\.[^/]*)?|PACKAGE(\.[^/]*)?|\.buck[^/]*)(/|$)' |
    LC_ALL=C grep -vE '^\.buckconfig$|^\.buckroot$|^tools/tests/fixtures/[^.]*/BUCK\.fixture$'; ways=("${PIPESTATUS[@]}"); [ "${ways[0]}" = 0 ] && [ "${ways[1]}" -le 1 ] && [ "${ways[-1]}" -le 1 ])" || { echo "wave5-check: the names of the files cannot be looked through" >&2; exit 2; }
if [ -n "$second" ]; then
    printf 'wave5-check: Buck2 reads this file by itself; put its lines into BUCK or .buckconfig: %s\n' "${second//$'\n'/ }" >&2
    exit 1
fi

turned="$(printf '%s\n' "$tracked" | LC_ALL=C grep -E '(^|/)\.gitattributes(/|$)'; ways=("${PIPESTATUS[@]}"); [ "${ways[0]}" = 0 ] && [ "${ways[1]}" -le 1 ] && [ "${ways[-1]}" -le 1 ])" || { echo "wave5-check: the names of the files cannot be looked through" >&2; exit 2; }
if [ -n "$turned" ]; then
    printf 'wave5-check: git reads this file and writes other bytes into the tree; take it away: %s\n' "${turned//$'\n'/ }" >&2
    exit 1
fi

links="$(set -o pipefail; git -C "$root" ls-files -s -z | LC_ALL=C sed -zn $'s/^120000 [^\t]*\t\\(.*\\)$/"\\1"/p' | LC_ALL=C tr '\0\n' '\n ')" || { echo "wave5-check: git cannot list the links" >&2; exit 2; }
if [ -n "$links" ]; then
    printf 'wave5-check: a link shows one file under two names; put the file itself here: %s\n' "${links//$'\n'/ }" >&2
    exit 1
fi

hidden="$(git config --file "$root/.gitmodules" --name-only --get-regexp '\.ignore$')"
case $? in
    0) printf 'wave5-check: .gitmodules only names a submodule and its source; take this setting away: %s\n' "${hidden//$'\n'/ }" >&2; exit 1 ;;
    1) ;;
    *) echo "wave5-check: git cannot read .gitmodules" >&2; exit 2 ;;
esac

kept="$(mktemp -d "${TMPDIR:-/tmp}/wave5-check.XXXXXX")" || { echo "wave5-check: cannot make a temporary directory" >&2; exit 2; }
names=()
jobs=()
trap '[ "${#jobs[@]}" -eq 0 ] || kill "${jobs[@]}" 2> /dev/null; rm -rf -- "$kept"' EXIT
trap 'exit 130' INT TERM
run_check() {
    local at="${#jobs[@]}"
    "$@" > "$kept/$at.out" 2> "$kept/$at.err" &
    jobs+=("$!")
    names+=("${*:2}")
}

if [ "$part" != debt ]; then
    run_check bash "$tools/evborders.sh" "$root"
    run_check bash "$tools/house.sh" check "$base"
    run_check bash "$tools/evshape.sh" check "$root"
fi
if [ "$part" != rest ]; then
    run_check bash "$tools/debtcheck.sh" "$base"
    run_check bash "$tools/evlock.sh" lint check grows "$base"
fi

count="${#jobs[@]}"
failed=0
for at in "${!jobs[@]}"; do
    wait "${jobs[$at]}"
    status=$?
    cat "$kept/$at.out"
    cat "$kept/$at.err" >&2
    if [ "$status" -ne 0 ]; then
        echo "wave5-check: '${names[$at]}' exited $status" >&2
        failed=$((failed + 1))
    fi
done
jobs=()

if [ "$failed" -ne 0 ]; then
    echo "wave5-check: $failed of $count checks failed against $base" >&2
    exit 1
fi
echo "wave5-check: $count of $count checks passed against $base"
