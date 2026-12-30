#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_report/src/view_report_glue.h"

enum { MARGIN_NIGHTS = 1, LINE_END_BYTES = 2 };

static bool shown_now(const view_report_subject *subject, const contracts_finding *finding) {
    if (finding->rule == CONTRACTS_RULE_TIMES_NOT_CONFIRMED) return finding->night < subject->tonight;
    if (finding->rule == CONTRACTS_RULE_ABOVE_NORM || finding->rule == CONTRACTS_RULE_BELOW_NORM) {
        return finding->night < subject->today;
    }
    return true;
}

static size_t first_findings(const view_report_subject *subject, const contracts_walk *wanted, contracts_found *found) {
    view_report_scratch *scratch = subject->scratch;
    size_t count;
    if (scratch->findings_person == wanted->person) {
        found->matched = scratch->findings_kept;
        return found->matched;
    }
    scratch->findings_person = 0;
    count = contracts_findings_next(wanted, found);
    if (found->matched > count) return count;
    scratch->findings_person = wanted->person;
    scratch->findings_kept = core_at_most_u32(count, UINT32_MAX);
    return count;
}

static bool month_rule(uint8_t rule) {
    return rule == CONTRACTS_RULE_NOT_APPROVED || rule == CONTRACTS_RULE_APPROVED_LATE ||
           rule == CONTRACTS_RULE_CHANGED_SINCE_APPROVAL;
}

static bool period_rule(uint8_t rule) {
    return rule == CONTRACTS_RULE_ABOVE_NORM || rule == CONTRACTS_RULE_BELOW_NORM;
}

static worktime_range period_bounds(const view_report_subject *subject, const contracts_finding *finding) {
    const staff_contract *contract = contracts_of(subject->book, finding->person, finding->night);
    worktime_range period = {.from_day = finding->night, .to_day = finding->night};
    worktime_range found = {0, 0};
    if (contract != NULL && worktime_period(contract, finding->night, &found)) return found;
    return period;
}

static void put_when(rows *builder, const view_report_subject *subject, const contracts_finding *finding) {
    worktime_range period;
    if (month_rule(finding->rule)) {
        words_put_month(builder, VIEW_REPORT_KEY_DAY, finding->night);
    } else if (period_rule(finding->rule)) {
        period = period_bounds(subject, finding);
        rows_literal(builder, "period ");
        words_put_date(builder, VIEW_REPORT_KEY_DAY, period.from_day);
        rows_literal(builder, " to ");
        words_put_date(builder, VIEW_REPORT_KEY_DAY, period.to_day);
    } else {
        view_report_put_wkd(builder, finding->night);
        rows_literal(builder, " ");
        words_put_date(builder, VIEW_REPORT_KEY_DAY, finding->night);
    }
    rows_literal(builder, " (rule ");
    rows_unsigned(builder, VIEW_REPORT_KEY_NUMBER, finding->rule);
    rows_literal(builder, ")");
}

static void put_finding(rows *builder, const view_report_subject *subject, const contracts_finding *finding) {
    rows_literal(builder, view_report_rule_word(finding->rule));
    rows_literal(builder, " ");
    put_when(builder, subject, finding);
}

static bool line_too_long(const view_report_run *run) {
    uint32_t line = rows_shown(run->builder) - rows_shown(&run->page.mark) + LINE_END_BYTES;
    return run->page.head + line > VIEW_REPORT_TEXT_BUDGET - VIEW_REPORT_NOT_SHOWN_RESERVE;
}

static void put_first(view_report_run *run, const contracts_finding *finding, const char *lead) {
    view_report_page_begin(run);
    rows_literal(run->builder, lead);
    put_finding(run->builder, run->subject, finding);
}

static void put_another(view_report_run *run, const contracts_finding *finding) {
    rows before = *run->builder;
    rows_literal(run->builder, ", ");
    put_finding(run->builder, run->subject, finding);
    if (!line_too_long(run)) return;
    rows_restore(run->builder, &before);
    rows_literal(run->builder, ",");
    view_report_page_end(run);
    put_first(run, finding, "Findings, continued: ");
}

static bool put_page(view_report_run *run, const contracts_finding *findings, size_t count, bool any) {
    for (size_t index = 0; index < count; index++) {
        if (!shown_now(run->subject, &findings[index])) continue;
        if (any) {
            put_another(run, &findings[index]);
        } else {
            put_first(run, &findings[index], "Findings: ");
        }
        any = true;
    }
    return any;
}

void view_report_report_findings(view_report_run *run, uint32_t person, bool with_months) {
    const view_report_subject *subject = run->subject;
    contracts_walk wanted = {.world = &subject->world, .range = {.from_day = run->range.from_day, .to_day = run->range.to_day},
                             .person = person, .without_months = !with_months};
    contracts_found found = {.items = subject->scratch->finding, .cap = VIEW_REPORT_FINDINGS_CAP};
    size_t count = first_findings(subject, &wanted, &found);
    bool any = put_page(run, found.items, count, false);
    while (found.matched > count) {
        count = contracts_findings_next(&wanted, &found);
        any = put_page(run, found.items, count, any);
    }
    if (!any) {
        view_report_page_begin(run);
        rows_literal(run->builder, "Findings: ");
    }
    rows_literal(run->builder, any ? "." : "none.");
    view_report_page_end(run);
}

typedef struct undeclared_walk {
    const view_report_subject *subject;
    const view_report_range *range;
    view_report_undeclared *totals;
} undeclared_walk;

static void take_undeclared(void *context, const view_report_item *shift) {
    undeclared_walk *walk = context;
    worktime_minutes minutes;
    if (shift->night < walk->range->from_day || shift->night > walk->range->to_day) return;
    if (contracts_declared(walk->subject->book, shift->person, shift->night)) return;
    if (walk->totals->shifts == 0 || shift->night < walk->totals->first_night) walk->totals->first_night = shift->night;
    walk->totals->shifts++;
    if (view_report_shift_minutes(walk->subject, shift, &minutes)) {
        walk->totals->worked = minutes.worked > INT32_MAX - walk->totals->worked ? INT32_MAX : walk->totals->worked + minutes.worked;
    }
}

static void count_undeclared(const view_report_run *run, uint32_t person, view_report_undeclared *totals) {
    undeclared_walk walk = {.subject = run->subject, .range = &run->range, .totals = totals};
    view_report_scan scan = {.subject = run->subject, .person = person, .visit = take_undeclared, .context = &walk, .buffer = 1};
    scan.window.from_utc = view_report_night_start(run->range.from_day - MARGIN_NIGHTS);
    scan.window.to_utc = view_report_night_start(run->range.to_day + 1 + MARGIN_NIGHTS);
    totals->shifts = 0;
    totals->worked = 0;
    totals->first_night = 0;
    view_report_each_shift(&scan);
}

static uint32_t next_undeclared(const view_report_run *run, uint32_t after, view_report_undeclared *found) {
    uint32_t person = view_report_next_person(run->subject, after);
    while (person != 0) {
        if (run->person == 0 || run->person == person) {
            count_undeclared(run, person, found);
            if (found->shifts > 0) return person;
        }
        person = view_report_next_person(run->subject, person);
    }
    return 0;
}

static void put_undeclared(view_report_run *run, uint32_t person, const view_report_undeclared *found) {
    view_report_page_begin(run);
    rows_literal(run->builder, "  ");
    view_report_put_person(run->builder, run->subject, person);
    rows_literal(run->builder, ": ");
    words_put_count(run->builder, VIEW_REPORT_KEY_COUNT, found->shifts, &(words_noun){"shift, ", "shifts, "});
    words_put_hours_minutes(run->builder, VIEW_REPORT_KEY_HOURS, found->worked);
    rows_literal(run->builder, "; first ");
    words_put_date(run->builder, VIEW_REPORT_KEY_DAY, found->first_night);
    view_report_page_end(run);
}

void view_report_report_undeclared(view_report_run *run) {
    view_report_undeclared found;
    uint32_t person = next_undeclared(run, 0, &found);
    view_report_page_begin(run);
    rows_literal(run->builder, "Not declared in ");
    view_report_put_range(run->builder, &run->range);
    rows_literal(run->builder, " (shifts by people without a labour contract):");
    rows_literal(run->builder, person == 0 ? " none." : "");
    view_report_page_end(run);
    while (person != 0) {
        put_undeclared(run, person, &found);
        person = next_undeclared(run, person, &found);
    }
}
