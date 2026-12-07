#!/bin/bash
# usage: mutate.sh <worktree>; each mutation must fail a directed test and the repeatable fuzz run
root=${1:-$PWD}
src=$root/systems/venue/staff/view_report/src
pkg=//systems/venue/staff/view_report
mutate() {
    local file=$1 from=$2 to=$3
    python3 -I - "$src/$file" "$from" "$to" <<'PY'
import sys
path, old, new = sys.argv[1:4]
text = open(path).read()
assert text.count(old) == 1, old
open(path, "w").write(text.replace(old, new))
PY
}
run() {
    cd "$root"
    export GIT_DIR=/nonexistent-for-buck2-identity
    local tests fuzz
    gate/tools/buck2 test $pkg/... --target-platforms toolchains//:linux_release >/dev/null 2>&1 && tests=survived || tests=killed
    gate/tools/buck2 build $pkg:view_report_fuzz__bin --target-platforms toolchains//:linux_fuzz --show-full-output 2>/dev/null | awk '{print $2}' > "${TMPDIR:-.}/fuzzbin"
    (cd "${TMPDIR:-.}" && setarch -R "$(cat fuzzbin)" -seed=1 -runs=200000 -reload=0 -rss_limit_mb=2048 >/dev/null 2>&1) && fuzz=survived || fuzz=killed
    unset GIT_DIR
    echo "$1: tests $tests, fuzz $fuzz"
}
while IFS='@' read -r name file from to; do
    mutate "$file" "$from" "$to"
    run "$name"
    git -C "$root" checkout -- systems/venue/staff/view_report/src
done <<'LIST'
sum_worked@view_report_week.c@    walk->totals->worked += minutes.worked;@    walk->totals->worked -= minutes.worked;
sum_converted@view_report_week.c@    walk->totals->converted += minutes.converted;@    walk->totals->converted -= minutes.converted;
sum_period@view_report_week.c@    walk->converted += minutes.converted;@    walk->converted -= minutes.converted;
rule_word@view_report_words.c@    return rule_words[rule];@    return rule_words[rule - 1];
has_receipts@view_report_cover_text.c@.receipts > 0) return true;@.receipts >= 0) return true;
any_fails@view_report_cover_text.c@return cover->registers[CONTRACTS_COVER_BAR].fails != 0 ||@return cover->registers[CONTRACTS_COVER_BAR].fails == 0 ||
incomplete_registers@view_report_cover_text.c@        if (cover->registers[reg].incomplete == 0) continue;@        if (cover->registers[reg].incomplete != 0) continue;
load_needed@view_report_cover_text.c@    } else if (bucket->declared < needed) {@    } else if (bucket->declared <= needed) {
failing_count@view_report_coverage.c@if (*state == VIEW_REPORT_STATE_FAILS) counted.failing++;@if (*state != VIEW_REPORT_STATE_FAILS) counted.failing++;
shown_tonight@view_report_findings.c@return finding->night < subject->tonight;@return finding->night <= subject->tonight;
belongs@view_report_findings.c@    if (finding->person == person) return true;@    if (finding->person != person) return true;
first_night@view_report_findings.c@if (walk->totals->shifts == 0 || shift->night@if (walk->totals->shifts != 0 || shift->night
undeclared_none@view_report_findings.c@person == 0 ? " none." : ""@person != 0 ? " none." : ""
page_offset@view_report_page.c@    if (index < page->offset) {@    if (index <= page->offset) {
default_nights@view_report_on.c@range->from_day = subject->tonight - VIEW_REPORT_DEFAULT_NIGHTS;@range->from_day = subject->tonight - VIEW_REPORT_DEFAULT_NIGHTS + 1;
LIST
git -C "$root" status --short systems/venue/staff/view_report/src
