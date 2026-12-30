#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_records/src/view_records_glue.h"

enum { VIEW_RECORDS_LEFT_RESERVE = 128 };

typedef struct view_records_breaks {
    rows *builder;
    const view_records_subject *subject;
    rows kept;
    uint32_t kept_lines;
    uint32_t lines;
} view_records_breaks;

static const char view_records_changed[] = "Not approved: the shifts changed while approving; call again.\n";

void view_records_fill_approve(rows *builder, const void *subject) {
    const view_records_subject *view_subject = subject;
    const staff_answered_records *event = view_subject->answered;
    rows_begin(builder, VIEW_RECORDS_SHAPE_HEAD);
    rows_literal(builder, "Approved the schedule of ");
    words_put_month(builder, VIEW_RECORDS_KEY_DAY, event->month_day);
    rows_literal(builder, ": ");
    words_put_count(builder, VIEW_RECORDS_KEY_COUNT, event->shifts, &(words_noun){"shift, ", "shifts, "});
    words_put_hours_minutes(builder, VIEW_RECORDS_KEY_TIME, event->minutes);
    rows_literal(builder, " planned.\n");
    if (event->late != 0u) rows_literal(builder, "Approved after the month started.\n");
}

static bool view_records_put_break(view_records_breaks *list, const contracts_finding *finding) {
    rows *builder = list->builder;
    rows_begin(builder, VIEW_RECORDS_SHAPE_LINE);
    rows_literal(builder, "- ");
    rows_literal(builder, view_records_rule_word(finding->rule));
    rows_literal(builder, " ");
    view_records_put_person(builder, list->subject, finding->person);
    rows_literal(builder, " ");
    view_records_put_finding_when(builder, list->subject, finding);
    rows_literal(builder, "\n");
    list->lines++;
    if (rows_shown(builder) < ROWS_TEXT_MAX - VIEW_RECORDS_LEFT_RESERVE) {
        list->kept = *builder;
        list->kept_lines = list->lines;
    }
    return rows_shown(builder) < ROWS_TEXT_MAX;
}

static bool view_records_put_all_breaks(view_records_breaks *list) {
    const view_records_subject *subject = list->subject;
    int32_t month_day = subject->answered->month_day;
    contracts_walk wanted = {.world = &subject->world, .range = {month_day, eutime_month_next(month_day) - 1}, .blocking_only = true};
    contracts_found page = {.items = subject->scratch->findings, .cap = VIEW_RECORDS_FINDINGS_CAP};
    size_t count = contracts_findings_next(&wanted, &page);
    while (count > 0) {
        for (size_t index = 0; index < count; index++) {
            if (!view_records_put_break(list, &page.items[index])) return false;
        }
        count = page.matched > count ? contracts_findings_next(&wanted, &page) : 0;
    }
    return true;
}

static void view_records_put_breaks(rows *builder, const view_records_subject *subject, uint32_t total) {
    view_records_breaks list = {.builder = builder, .subject = subject, .kept = *builder, .kept_lines = 0, .lines = 0};
    if (view_records_put_all_breaks(&list)) return;
    rows_restore(builder, &list.kept);
    rows_begin(builder, VIEW_RECORDS_SHAPE_HEAD);
    rows_literal(builder, "More not shown: ");
    words_put_count(builder, VIEW_RECORDS_KEY_COUNT, total - list.kept_lines, &(words_noun){"break", "breaks"});
    rows_literal(builder, "; get_labour_report with a person shows them.\n");
}

static void view_records_put_broken_rules(rows *builder, const view_records_subject *subject, const contracts_breaks *breaks) {
    rows_literal(builder, "Refused: the schedule of ");
    words_put_month(builder, VIEW_RECORDS_KEY_DAY, subject->answered->month_day);
    rows_literal(builder, " breaks ");
    words_put_count(builder, VIEW_RECORDS_KEY_COUNT, breaks->rules, &(words_noun){"rule", "rules"});
    rows_literal(builder, "; nothing approved.\n");
    view_records_put_breaks(builder, subject, breaks->findings);
}

static void view_records_put_unplanned(rows *builder, const view_records_subject *subject) {
    contracts_print print;
    if (!contracts_fingerprint(&subject->world, subject->answered->month_day, &print)) {
        view_records_put_not_recorded(builder, "approved");
        return;
    }
    if (print.shifts != 0u) {
        rows_literal(builder, view_records_changed);
        return;
    }
    rows_literal(builder, "Refused: ");
    words_put_month(builder, VIEW_RECORDS_KEY_DAY, subject->answered->month_day);
    rows_literal(builder, " has no planned shift of a declared person; nothing approved.\n");
}

static void view_records_put_state_refusal(rows *builder, const view_records_subject *subject) {
    contracts_breaks breaks = contracts_breaks_of(&subject->world, subject->answered->month_day);
    if (breaks.findings > 0) {
        view_records_put_broken_rules(builder, subject, &breaks);
        return;
    }
    view_records_put_unplanned(builder, subject);
}

void view_records_fill_approve_refused(rows *builder, const void *subject) {
    const view_records_subject *view_subject = subject;
    uint8_t reason = view_subject->answered->reason;
    if (reason == 0) {
        view_records_put_state_refusal(builder, view_subject);
    } else if (reason == STAFF_CONTRACT_REASON_STAGING) {
        rows_literal(builder, view_records_changed);
    } else {
        view_records_put_refusal(builder, view_subject, "approved");
    }
}
