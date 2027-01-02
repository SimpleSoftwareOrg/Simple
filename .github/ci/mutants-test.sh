#!/usr/bin/env bash
# .github/ci/mutants-test.sh: what mutants.sh asks for and when it is red, with stand-ins for the image, Buck2, the judge and the gate's tool: the list of the
# library stands in the summary whatever it says, and a step that leaves nothing behind is red.
set -uo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
fail=0 cases=0
ci="$work/.github/ci"
mkdir -p "$ci" "$work/gate/tools" "$work/tools/facts_rules" "$work/judge"
cp "$here/mutants.sh" "$here/mutants.txt" "$ci/"
printf '#!/usr/bin/env bash\nprintf "libc\\njudge//made:judge\\n"\n' > "$work/tools/facts_rules/check.sh"
cat > "$work/gate/tools/mutants.sh" << 'TOOL'
#!/usr/bin/env bash
echo "$@" >> "$WORK/asked"
[ "$1" != "$(cat "$WORK/breaks")" ] || exit 2
case "$1" in
  choose) echo //next:one ;;
  plan) mkdir -p "$2/grade/simple/gate-mutants"; echo simple//grade/simple/gate-mutants:mutants ;;
  report) [ "$(cat "$WORK/breaks")" = empty ] || echo "### $3: 3 changes that no test noticed" ;;
esac
TOOL
cat > "$ci/in-image.sh" << 'IMAGE'
#!/usr/bin/env bash
case " $* " in
  *" uquery "*) [ "$(cat "$WORK/breaks")" != uquery ] || exit 3; echo '{}' ;;
  *" build "*) [ "${FUZZ_NAMES_ONLY-unset}" = "" ] || exit 9
    [ "$(cat "$WORK/breaks")" != build ] || exit 3
    case "$*" in *"-c rigor.grade_root=simple//grade -c rigor.mutants_list=1 "*) ;; *) exit 9 ;; esac
    [ -d "$WORK/grade/simple/gate-mutants" ] || exit 9
    echo "judge//made:judge $WORK/judge"
    [ "$(cat "$WORK/breaks")" = silent ] || echo "simple//grade/simple/gate-mutants:mutants $WORK/report.json" ;;
esac
IMAGE
chmod +x "$ci"/*.sh "$work/gate/tools/mutants.sh" "$work/tools/facts_rules/check.sh"
echo '{}' > "$work/report.json"
expect() { # expect WHAT BREAKS CODE TEXT [MODULE]: TEXT stands in the log, in what the tool was asked, or in the summary
  local code=0
  cases=$((cases + 1))
  echo "$2" > "$work/breaks"; : > "$work/asked"; : > "$work/summary"
  (cd "$work" && WORK="$work" GITHUB_STEP_SUMMARY="$work/summary" "$ci/mutants.sh" "$work/out" ${5:+"$5"}) > "$work/log" 2>&1 || code=$?
  if [ "$code" != "$3" ] || ! cat "$work/log" "$work/asked" "$work/summary" | grep -qF -- "$4" || [ -e "$work/grade/simple" ]; then
    echo "mutants-test: $1: exit $code, $(cat "$work/log")"; fail=1
  fi
}
expect "the list is in the summary" none 0 "### //next:one: 3 changes that no test noticed"
[ -s "$work/summary" ] || { echo "mutants-test: nothing in the summary"; fail=1; }
expect "the library is the one of the clock" none 0 "choose $ci/mutants.txt $work/out.targets "
expect "a library by name" none 0 "report $work/judge/rigor //this:one $work/report.json grade/simple/gate-mutants/left.txt" //this:one
expect "Buck2 names nothing" uquery 1 "could not name the libraries"
expect "no library is next" choose 1 "no library is next"
expect "no plan" plan 1 "no plan for //next:one"
expect "no build" build 1 "the changes of //next:one did not build"
expect "a build without a report" silent 1 "no report of //next:one"
expect "no list" report 1 "no list of //next:one"
expect "an empty list" empty 1 "an empty list of //next:one"
[ "$fail" = 0 ] && echo "mutants-test: $cases cases ok"
exit "$fail"
