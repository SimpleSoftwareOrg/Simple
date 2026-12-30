#!/usr/bin/env bash
# .github/ci/select.sh BASE OUT: what a pull request or a merge group has to build and test, from the build graph: the packages of every target whose hash
# differs between BASE and HEAD, or that BASE does not have. Buck2 hashes a target with its attributes, its source files' contents and all
# it depends on (`targets --show-target-hash`), per platform (release, san, fuzz), so a changed header selects all its dependents.
# Writes OUT/scope: `some`, `none` (nothing that a target reads: no leg runs) or `all`; with `some` also OUT/release and OUT/san (packages,
# as plan.sh names them), OUT/fuzz (fuzz_run targets) and OUT/near, those of them near the change: in a package that owns a changed file, or
# whose program itself names a target of such a package in its deps. What a smoke reaches only through its library is not near: for a header of
# lib/base/core that would be 545 of 686 smokes, and not 45 (docs/ci.md, "Fewer tries"). Without an answer of Buck2 all are near.
# Says on stdout what it chose and why. `all` is the answer to every doubt: a change of
# the gate pin, the root configuration, a macro or a CI file, a changed file that no changed target owns, a graph Buck2 cannot read. Two kinds
# of files are no doubt: documentation, and the files of checks-only.txt as long as no BUCK or source file names them (checks-only-named.sh).
# Of the CI files these select nothing: those of checks-only.txt, which only `checks` runs, and the two tables of measured seconds, which divide
# the work over the jobs and cannot drop a target (fuzz-test.sh, timings-test.sh). Pull requests use this, and merge groups when the queue selects
# (way.sh); main runs everything. Run from Simple's root after setup.sh, with BASE's commit fetched. Leaves BASE's tree in OUT/base and the Buck2 daemons running
# (a throwaway runner). Tested by select-test.sh.
set -uo pipefail
export LC_ALL=C
base="$1" out="$2"
mkdir -p "$out"
work="$(mktemp -d)"
client="$PWD/gate/tools/buck2"
buck() { GIT_DIR=/nonexistent-for-buck2-identity "$client" "$@"; } # no version control lookups by Buck2
finish() { # finish SCOPE REASON
  rm -rf "$work"
  echo "$1" > "$out/scope"
  echo "select: $1: $2"
  exit 0
}
hashes() { # hashes MODE: "TARGET HASH" of every target of Simple that MODE's platform can build, in the current tree
  buck targets --config-file .github/ci/local.buckconfig --target-platforms "toolchains//:linux_$1" --show-target-hash \
    --target-hash-function strong --target-hash-recursive true simple//... 2> "$work/err" | sort
}
owners() { # owners LIST: "FILE<TAB>TARGET" for every target that owns a file of LIST, in the current tree
  buck uquery --config-file .github/ci/local.buckconfig --json 'owner(%s)' "@$1" 2> "$work/err" \
    | jq -r 'to_entries[] | .key as $file | .value[] | "\($file)\t\(.)"'
}
git diff --ignore-submodules=none --no-renames --name-only "$base" HEAD > "$work/files" || finish all "no diff against $base"
[ -s "$work/files" ] || finish all "no changed file"
tables='^\.github/ci/(fuzz-seconds|timings)\.tsv$'
mapfile -t listed < <(sed -E '/^(#|$)/d; s/^/:(glob)/' .github/ci/checks-only.txt)
[ "${#listed[@]}" -gt 0 ] || finish all "checks-only.txt names no file"
git diff --ignore-submodules=none --no-renames --name-only "$base" HEAD -- "${listed[@]}" > "$work/checks" || finish all "no diff of the files of checks-only.txt"
named="$(.github/ci/checks-only-named.sh < "$work/checks")" || finish all "cannot look for the names of the files of checks-only.txt"
[ -z "$named" ] || finish all "a file of checks-only.txt is named elsewhere: $(head -n 1 <<< "$named" | cut -c 1-300)"
grep -E "$tables" "$work/files" >> "$work/checks"
shared="$(grep -vxFf <(grep '^\.github/ci/' "$work/checks") "$work/files" | grep -m 1 -E '^(gate|\.gitmodules|\.buck.*|\.github/.*)$|\.bzl$|(^|/)PACKAGE$')"
[ -z "$shared" ] || finish all "$shared changed (gate pin, root configuration, macro or CI file)"
tree="$out/base"
if [ -d "$tree" ]; then git -C "$tree" checkout -q --detach --force "$base"; else git worktree add -q --detach "$tree" "$base"; fi || finish all "no tree of $base"
rm -rf "$tree/gate" && cp -a gate "$tree/gate" || finish all "no gate for the tree of $base"
for mode in release san fuzz; do
  hashes "$mode" > "$work/head.$mode" || finish all "Buck2 cannot read the graph of HEAD ($mode): $(grep -m 1 -A 1 failed "$work/err" | tr '\n' ' ')"
  (cd "$tree" && hashes "$mode") > "$work/base.$mode" || finish all "Buck2 cannot read the graph of the base ($mode)"
  [ -s "$work/head.$mode" ] && [ -s "$work/base.$mode" ] || finish all "no target in the graph ($mode)"
  comm -23 "$work/head.$mode" "$work/base.$mode" | cut -d' ' -f1 > "$work/changed.$mode"
  comm -13 "$work/head.$mode" "$work/base.$mode" | cut -d' ' -f1 > "$work/old.$mode"
done
cat "$work"/changed.* "$work"/old.* | sort -u > "$work/changed"
{ owners "$work/files" && (cd "$tree" && owners "$work/files"); } > "$work/owners" || finish all "Buck2 cannot name the owners of the changed files"
lost="$(awk -F'\t' 'FILENAME == ARGV[1] { changed[$1] = 1; next } FILENAME == ARGV[2] { if ($2 in changed) placed[$1] = 1; else if (!($1 in placed)) owned[$1] = 1; next }
  FILENAME == ARGV[3] { checks[$0] = 1; next }
  ($0 in placed) || /(^|\/)BUCK$/ { next }
  !($0 in owned) && (($0 in checks) || /^(docs|plan)\// || /\.md$/ || /^(LICENSE|NOTICE)$/) { next }
  { print }' "$work/changed" "$work/owners" "$work/checks" "$work/files")"
[ -z "$lost" ] || finish all "$(wc -l <<< "$lost") changed files that no changed target owns: $(head -n 5 <<< "$lost" | tr '\n' ' ')"
for mode in release san; do sed -n 's#^simple//\(.*\):.*#\1#p' "$work/changed.$mode" | sort -u > "$out/$mode"; done
buck uquery --config-file .github/ci/local.buckconfig 'kind(fuzz_run, simple//...)' 2> "$work/err" | sort > "$work/smokes" && [ -s "$work/smokes" ] ||
  finish all "Buck2 cannot list the fuzz smokes"
sort -u "$work/changed.fuzz" | comm -12 - "$work/smokes" > "$out/fuzz"
{ cut -f2 "$work/owners" | sed 's/:.*//'; sed -nE 's#^((.*)/)?BUCK$#simple//\2#p' "$work/files"; } | sort -u > "$work/packages"
cp "$out/fuzz" "$out/near"
if [ -s "$out/fuzz" ] && buck uquery --config-file .github/ci/local.buckconfig --json --output-attribute '^deps$' 'filter("__bin$", simple//...)' > "$work/deps" 2> "$work/err"; then
  jq -r 'to_entries[] | (.key | sub("__bin$"; "")) as $smoke | ($smoke, .value.deps[]?) | "\($smoke)\t\(sub(":.*"; ""))"' "$work/deps" |
    awk -F'\t' 'FILENAME == ARGV[1] { changed[$1] = 1; next } FILENAME == ARGV[2] { known[$1] = 1; if ($2 in changed) near[$1] = 1; next }
      ($1 in near) || !($1 in known)' "$work/packages" - "$out/fuzz" > "$work/near" && cp "$work/near" "$out/near"
fi
tests() { grep -c '_results$' "$work/changed.$1"; }
all() { grep -c '_results ' "$work/head.$1"; }
[ -s "$out/release" ] || [ -s "$out/san" ] || [ -s "$out/fuzz" ] || finish none "$(wc -l < "$work/files") changed files, none changes a target"
finish some "$(wc -l < "$work/files") changed files reach $(wc -l < "$out/release") packages, $(tests release) of $(all release) release and $(tests san) of $(all san) san tests, $(wc -l < "$out/fuzz") of $(wc -l < "$work/smokes") fuzz smokes, $(wc -l < "$out/near") near"
