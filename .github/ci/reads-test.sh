#!/usr/bin/env bash
# .github/ci/reads-test.sh: reads.sh on small answer files in a throwaway repository, with a stand-in gh: what is shown, what needs the
# label access:ok, and what no label lets through. The label's own rules are shape-test.sh's, on the same approved.sh. Run by `checks`.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
answers=apps/club/app/tests/reads
log=apps/club/app/tests/club_reads_log.c
buck=apps/club/app/BUCK
quarantine=.github/ci/quarantine.txt
mkdir -p "$work/bin" "$work/repo/$answers" "$work/repo/apps/club/reads" "$work/repo/.github/ci"
cat > "$work/bin/gh" << 'GH'
#!/usr/bin/env bash
case "$*" in
  *issues/7/labels*) printf '%s\n' "$LABELS" ;;
  *pulls/7*) echo 0123456789012345678901234567890123456789 ;;
  *actions/runs?head_sha=*) echo 2026-12-15T10:00:00Z ;;
  *issues/7/events*) echo "$LABELED" ;;
  *) echo "unexpected gh $*" >&2; exit 1 ;;
esac
GH
chmod +x "$work/bin/gh"
cd "$work/repo"
git init -q
export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@localhost GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@localhost
export PATH="$work/bin:$PATH" GITHUB_REPOSITORY=o/r GH_TOKEN=none SHA=0 EVENT=pull_request PR=7 REF=none
git commit -qm "before the answers" --allow-empty
none="$(git rev-parse HEAD)"
asked=apps/club/app/tests/club_reads_calls.c
for file in "$log" "$asked" .github/ci/reads.sh; do echo one > "$file"; done
cat > "$buck" << 'BUCK'
c_embed(name = "reads_owner", src = "tests/reads/1-owner.txt", symbol = "club_reads_owner")

c_test(
    name = "club_reads_test",
    srcs = ["tests/club_reads_log.c"],
    deps = [
        ":reads_owner",
    ],
)

c_test(name = "another_test", srcs = ["tests/another_test.c"])
BUCK
echo "# club_reads_test is named in a comment" > "$quarantine"
printf "never green hat\nhidden profile gone\n" > "$answers/0-never.txt"
cat > "$answers/1-owner.txt" << 'ANSWERS'
person owner
call cases get a
answer shown
> Case a | open
erased cases person gone
answer error
> Not found: no profile gone
ANSWERS
cat > "$answers/2-staff.txt" << 'ANSWERS'
person staff
call cases get a
answer error
> Not found: no case a
call knowhow list
answer shown
> 1 | Opening
> 2 | Closing
erased cases person gone
answer error
> Not found: no profile gone
ANSWERS
git add . && git commit -qm base
base="$(git rev-parse HEAD)" bad=0 n=0
export LABELED=2026-12-15T11:00:00Z
try() { # try NAME WANT TEXT LABELS COMMAND...: the exit code and a piece of the output; FROM: the commit compared with
  local name="$1" want="$2" text="$3" labels="$4" got=0 out
  shift 4
  git checkout -q "$base"
  "$@"
  git add -A . && git commit -qm change --allow-empty
  out="$(LABELS="$labels" "$here/reads.sh" "${FROM:-$base}" 2>&1)" || got=$?
  n=$((n + 1))
  if [ "$got" != "$want" ] || ! grep -qF -- "$text" <<< "$out"; then echo "reads-test: $name: exit $got, want $want and '$text':"; echo "$out"; bad=1; fi
}
owner() { sed -i -E "$1" "$answers/1-owner.txt"; }
staff() { sed -i -E "$1" "$answers/2-staff.txt"; }
ok=access:ok
find_a='/^> Not found: no case a$/{s/.*/> Case a/}; 3s/error/shown/'
gone='/^erased/,$d'
try "no change" 0 "no answer changed" "" true
FROM="$none" try "a base without answers" 0 "nothing to compare" "" true
try "less in cases" 0 "shows no more than before" "" owner 's/ \| open//'
try "more in knowhow" 0 "something new, outside cases: 3 | Cleaning" "" staff '/Closing/s/$/\n> 3 | Cleaning/'
try "more in cases" 1 "sees more than before: Victim" "" owner '/Case a/s/$/\n> Victim/'
try "the label is named" 1 "sets the label access:ok on #7" "" staff "$find_a"
try "another lock's label" 1 "refused" oneway:ok staff "$find_a"
try "not found becomes a case, with the label" 0 "let through by the label access:ok" "$ok" staff "$find_a"
LABELED=2026-12-15T09:00:00Z try "the label before the last push" 1 "the lead reads it again" "$ok" staff "$find_a"
try "an answer becomes an error" 1 "no label allows this" "$ok" owner '3s/shown/error/'
taken='/^> Case a/{s/.*/> Not found: there is no case a/}; 3s/shown/error/'
try "access is taken away" 1 "may no longer see this" "" owner "$taken"
try "access is taken away, with the label" 0 "let through" "$ok" owner "$taken"
try "an answer in knowhow becomes an error" 1 "the answer became an error" "$ok" staff 's/answer shown/answer error/'
try "a call goes" 1 "no longer compared" "" staff '/^call knowhow/,/Closing/d'
try "a call goes, with the label" 0 "let through" "$ok" staff '/^call knowhow/,/Closing/d'
try "a person's file goes" 1 "this person is no longer compared" "" rm "$answers/2-staff.txt"
try "all answers go" 1 "restore it" "$ok" rm -r "$answers"
try "the erased profile is shown" 1 "no label allows this" "$ok" staff 's/Opening/Opening, green hat/'
try "the erased profile's number is shown" 1 "no label allows this" "$ok" owner 's/open/profile gone/'
try "the erased profile is answered" 1 "no label allows this" "$ok" owner 's/^> Not found.*/> A profile/'
try "nobody asks for the erased profile" 1 "no label allows this" "$ok" sed -i -E "$gone" "$answers/1-owner.txt" "$answers/2-staff.txt"
try "one person no longer asks for it" 1 "no label allows this" "$ok" staff "$gone"
try "a text of it is no longer looked for" 1 "no longer looked for" "$ok" sed -i 's/green/red/' "$answers/0-never.txt"
try "its file goes" 1 "could not be compared" "$ok" rm "$answers/0-never.txt"
try "a file that cannot be read" 1 "could not be compared" "$ok" owner '1s/^/word /'
for file in "$log" "$asked" .github/ci/reads.sh; do try "$file changes" 1 "$file" "" sed -i s/one/two/ "$file"; done
try "the log changes, with the label" 0 "let through" "$ok" sed -i s/one/two/ "$log"
try "the test goes" 1 "has no club_reads_test" "" sed -i 's/    name/    # name/' "$buck"
elsewhere() { cp -r "$answers" "${answers}_now" && sed -i 's|tests/reads/|tests/reads_now/|' "$buck" && sed -i 's/open/open, b/' "${answers}_now/1-owner.txt"; }
try "the test reads other answers" 1 "what club_reads_test is built from" "" elsewhere
other_log() { cp "$log" "${log%.c}_new.c" && sed -i 's/reads_log\.c/reads_log_new.c/' "$buck"; }
try "the test has another log" 1 "what club_reads_test is built from" "" other_log
try "the test has another part" 1 "what club_reads_test is built from" "" sed -i 's/":reads_owner"/":other"/' "$buck"
try "another test changes" 0 "no answer changed" "" sed -i 's/another_test\.c/other_test.c/' "$buck"
hold_back() { echo "//apps/club/app:club_reads_test club_reads/x  slow; none" >> "$quarantine"; }
try "the test is quarantined" 1 "names club_reads_test" "" hold_back
try "the test is quarantined, with the label" 0 "let through" "$ok" hold_back
long_buck() { printf '# filler line %.0s\n' {1..20000} >> "$buck"; }
long_list() { hold_back && printf '//lib:other_test other/x  slow; none %.0s\n' {1..20000} >> "$quarantine"; }
for turn in 1 2 3 4 5; do
  try "the test stands early in a long BUCK file ($turn)" 0 "no answer changed" "" long_buck
  try "the test stands early in a long quarantine list ($turn)" 1 "names club_reads_test" "" long_list
done
start="$base"
git checkout -q "$base" && hold_back && git commit -qam held && base="$(git rev-parse HEAD)"
try "a quarantine from before is only said" 0 "nothing holds the build" "" true
base="$start"
git checkout -q "$base" && git mv "$answers" apps/club/app/tests/elsewhere && git commit -qm moved
FROM="$(git rev-parse HEAD)" try "the answers were somewhere else" 1 "keep the folder" "$ok" true
try "a changed comparison does not hide an error" 1 "no label allows this" "$ok" sed -i 's/one/two/; 3s/shown/error/' "$log" "$answers/1-owner.txt"
[ "$bad" = 0 ] || exit 1
echo "reads-test: $n of $n cases ok"
