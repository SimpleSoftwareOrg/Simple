#!/usr/bin/env bash
# .github/ci/select-test.sh [first|second]: select.sh on changes committed in a throwaway tree of HEAD. The answer for a changed header of a library
# is held to another query of Buck2, the reverse dependencies of the header's owners: every package and fuzz smoke among them, and no other. The smokes
# near it are held to that query with one step only, and to its own package. Then what selects nothing (documentation, a file of checks-only.txt, the tables of seconds), what selects everything (gate pin, configuration, CI file,
# a file no target owns, a file of checks-only.txt that a source or a BUCK file names), and a deleted source file, a new package and a comment in a
# BUCK file. The word chooses one half of the cases; without it both run, side by side, each in a tree of its own. Run from Simple's root after
# setup.sh; when the selection or what it rests on changed, `checks` runs the first half and `checks-debt` the second.
set -euo pipefail
export LC_ALL=C GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@localhost GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@localhost
case "${1:-}" in '' | first | second) ;; *) echo "usage: .github/ci/select-test.sh [first|second]" >&2; exit 2 ;; esac
root="$PWD" top="$(mktemp -d)"
done_() {
  for at in "$top"/*/tree "$top"/*/out/base; do [ ! -d "$at" ] || (cd "$at" && GIT_DIR=/nonexistent "$root/gate/tools/buck2" kill > /dev/null 2>&1) || true; done
  rm -rf "$top"
  git -C "$root" worktree prune
}
trap done_ EXIT
start="$(git rev-parse HEAD)" bad=0
blocks=apps/club/face/blocks block="$(git ls-files 'apps/club/face/blocks/*.json' | head -n 1)" gone="$(git ls-files 'lib/fmt/cred/src/*.c' | head -n 1)"
enter() { # enter HALF: a tree of HEAD for it, and select.sh as it is here
  work="$top/$1" && tree="$work/tree" out="$work/out"
  mkdir "$work"
  git worktree add -q --detach "$tree" HEAD
  rmdir "$tree/gate" && cp -a gate "$tree/gate"
  cp .github/ci/select.sh "$work/select.sh"
  cd "$tree"
  mv gate/tools/buck2 gate/tools/buck2.real
  cat > gate/tools/buck2 <<'EOF'
#!/usr/bin/env bash
# Buck2, but the hashes of the base's tree are asked once for each commit it stands at and then given again: half of the time of a case.
set -euo pipefail
real="${BASH_SOURCE[0]}.real"
[ "${1:-}" = targets ] && [[ $PWD == */out/base ]] || exec "$real" "$@"
kept="$PWD/../kept.$({ env -u GIT_DIR git rev-parse HEAD && printf '%s\n' "$@"; } | sha256sum | cut -c1-64)"
[ -s "$kept" ] || { "$real" "$@" > "$kept.new" && mv "$kept.new" "$kept"; }
cat "$kept"
EOF
  chmod +x gate/tools/buck2
}
say() { if [ "$1" = ok ]; then echo "select-test: $2: ok"; else echo "select-test: $2: WRONG: $3"; bad=1; fi; }
change() { # change NAME SCOPE: commits the tree's changes, selects against HEAD, expects SCOPE; leaves the answer in OUT
  local answer
  git add -A -- . ':!gate' && git commit -q --no-verify -m "$1"
  answer="$("$work/select.sh" "$start" "$out")"
  if [ "$(cat "$out/scope")" = "$2" ]; then say ok "$1: $answer"; else say no "$1" "$answer"; fi
}
back() { git reset -q --hard "$start"; }
dependents() { # dependents MODE FILE: the targets that depend on FILE's owners, by cquery
  GIT_DIR=/nonexistent gate/tools/buck2 cquery --config-file .github/ci/local.buckconfig --target-platforms "toolchains//:linux_$1" \
    "rdeps(simple//..., owner('$2'))" 2> /dev/null | sed 's/ (.*//' | sort -u
}
same() { # same NAME WANT GOT: files with the same, not empty, lines
  if [ -s "$2" ] && cmp -s "$2" "$3"; then say ok "$1 ($(wc -l < "$2"))"; else say no "$1" "$(diff "$2" "$3" | head -n 5 | tr '\n' ' ')"; fi
}
first_half() {
  GIT_DIR=/nonexistent gate/tools/buck2 uquery --config-file .github/ci/local.buckconfig 'kind(fuzz_run, simple//...)' 2> /dev/null | sort > "$work/smokes"
  for header in lib/base/core/arena.h lib/fmt/cred/cred.h; do
    echo '/* changed */' >> "$header"
    change "$header changed" some
    for mode in release san; do
      dependents "$mode" "$header" | sed -n 's#^simple//\(.*\):.*#\1#p' | sort -u > "$work/want"
      same "every $mode package that depends on $header" "$work/want" "$out/$mode"
    done
    dependents fuzz "$header" | comm -12 - "$work/smokes" > "$work/want"
    same "every fuzz smoke that depends on $header" "$work/want" "$out/fuzz"
    package="$(dirname "$header")"
    { GIT_DIR=/nonexistent gate/tools/buck2 cquery --config-file .github/ci/local.buckconfig --target-platforms toolchains//:linux_fuzz \
        "rdeps(simple//..., simple//$package:, 1)" 2> /dev/null | sed -n 's/__bin (.*//p'
      grep "^simple//$package:" "$work/smokes" || true; } | sort -u | comm -12 - "$work/smokes" > "$work/want"
    same "every fuzz smoke near $header" "$work/want" "$out/near"
    back
  done
  dependents release "$gone" | sed -n 's#^simple//\(.*\):.*#\1#p' | sort -u > "$work/want"
  git rm -q "$gone"
  change "$gone deleted" some
  same "every release package that depended on $gone" "$work/want" "$out/release"
  back
  echo changed >> docs/ci.md && change "documentation changed" none && back
  echo '# changed' >> tools/evscopes.toml && change "file that only checks reads" none && back
  echo '# changed' >> tools/evscopes.toml && echo changed > tools/unowned.txt && change "file that only checks reads, and one that no target owns" all && back
  echo '# changed' >> .github/ci/tool-tests.sh && change "a CI script that only checks runs" none && back
  echo >> "$block" && echo >> apps/club/clubd/tests/club_js_press_test.mjs && echo '# changed' >> lib/io/gitrun/tests/real_git.sh && change "files under three patterns" none && back
  git mv "$block" "$blocks/new_name.json" && change "a file under a pattern, new, and one deleted" none && back
}
second_half() {
  echo changed > "$blocks/unowned.txt" && echo >> "$block" && change "an unknown file beside those of a pattern" all && back
  mkdir "$blocks/deep" && echo '{}' > "$blocks/deep/new.json" && change "a file one folder below a pattern" all && back
  echo >> "$block" && echo "/* $block */" >> lib/fmt/cred/src/"$(basename "$gone")" && change "a file under a pattern that a source names" all && back
  echo >> "$block" && echo "# //$blocks:$(basename "$block")" >> lib/fmt/cred/BUCK && change "a file under a pattern that a BUCK file names" all && back
  echo >> "$block" && printf '\nc_embed(name = "read", src = "blocks/%s", symbol = "face_read")\n' "$(basename "$block")" >> apps/club/face/BUCK
  change "a file under a pattern that a target reads" some
  echo apps/club/face > "$work/want" && same "only its package" "$work/want" "$out/release"
  back
  helpers=systems/posting/editorial/drafting/tests/drafting_history_helpers.h
  echo '/* changed */' >> "$helpers" && change "a header that only tests include" some && back
  for table in fuzz-seconds timings; do sed -i 1d ".github/ci/$table.tsv" && change "$table.tsv, the table of measured seconds" none && back; done
  sed -i 1d .github/ci/fuzz-seconds.tsv && echo >> .github/ci/quarantine.txt && change "a table of seconds and another CI file" all && back
  sed -i 1d .github/ci/fuzz-seconds.tsv && echo changed > tools/unowned.txt && change "a table of seconds and a file that no target owns" all && back
  echo '# changed' >> lib/fmt/cred/BUCK && change "comment in a BUCK file" none && back
  echo '# changed' >> .buckconfig && change "root configuration changed" all && back
  echo '# changed' >> .github/ci/test.sh && change "CI file changed" all && back
  echo changed > tools/unowned.txt && change "file that no target owns" all && back
  echo changed > lib/fmt/cred/unowned.txt && change "file in a package that no target owns" all && back
  git update-index --cacheinfo 160000,0123456789012345678901234567890123456789,gate && change "gate pin changed" all && back
  mkdir lib/fmt/cred_new && cp lib/fmt/cred/cred.h lib/fmt/cred_new/new.h
  printf 'load("@gate//rules:c.bzl", "c_library")\n\nc_library(\n    name = "new",\n    srcs = [],\n    headers = ["new.h"],\n    deps = [],\n)\n' > lib/fmt/cred_new/BUCK
  change "new package" some
  echo lib/fmt/cred_new > "$work/want" && same "only the new package" "$work/want" "$out/release"
  back
  git config --file .gitmodules submodule.gate.ignore all && git add .gitmodules && git commit -q --no-verify -m "a base with a setting for the submodule"
  first="$start" start="$(git rev-parse HEAD)"
  git update-index --cacheinfo 160000,0123456789012345678901234567890123456789,gate && echo changed >> docs/ci.md
  change "gate pin and documentation changed on a base with a setting for the submodule" all
  asks="$(sed -e ':a' -e '/\\$/N; s/ *\\\n */ /; ta' .github/workflows/ci.yml | sed -nE 's#^ *(\.github/ci/when\.sh --here select-[a-z]+ .* -- )\.github/ci/select-test\.sh (first|second)$#\1echo starts-\2#p')"
  ran="$(BASE="$start" EVENT=pull_request bash -ec "$asks" | grep '^starts-' | sort | tr '\n' ' ')" || ran="failed"
  if [ "$ran" = "starts-first starts-second " ]; then say ok "ci.yml starts both halves then"; else say no "ci.yml starts both halves then" "$ran of: $asks"; fi
  back
  start="$first" && back
}
pids=()
for half in ${1:-first second}; do
  (enter "$half"; if [ "$half" = first ]; then first_half; else second_half; fi; exit "$bad") &
  pids+=($!)
done
for pid in "${pids[@]}"; do wait "$pid" || bad=1; done
exit "$bad"
