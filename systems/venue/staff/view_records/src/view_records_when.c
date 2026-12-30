#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_records/src/view_records_glue.h"

static bool view_records_month_rule(uint8_t rule) {
    return rule == CONTRACTS_RULE_NOT_APPROVED || rule == CONTRACTS_RULE_APPROVED_LATE ||
           rule == CONTRACTS_RULE_CHANGED_SINCE_APPROVAL;
}

static bool view_records_period_rule(uint8_t rule) {
    return rule == CONTRACTS_RULE_ABOVE_NORM || rule == CONTRACTS_RULE_BELOW_NORM;
}

static worktime_range view_records_period_of(const view_records_subject *subject, const contracts_finding *finding) {
    const staff_contract *contract = contracts_of(subject->book, finding->person, finding->night);
    worktime_range range = {finding->night, finding->night};
    worktime_range found;
    if (contract != NULL && worktime_period(contract, finding->night, &found)) return found;
    return range;
}

void view_records_put_finding_when(rows *builder, const view_records_subject *subject, const contracts_finding *finding) {
    if (view_records_month_rule(finding->rule)) {
        words_put_month(builder, VIEW_RECORDS_KEY_DAY, finding->night);
    } else if (view_records_period_rule(finding->rule)) {
        worktime_range range = view_records_period_of(subject, finding);
        rows_literal(builder, "period ");
        words_put_date(builder, VIEW_RECORDS_KEY_DAY, range.from_day);
        rows_literal(builder, " to ");
        words_put_date(builder, VIEW_RECORDS_KEY_DAY, range.to_day);
    } else {
        view_records_put_weekday(builder, finding->night);
        rows_literal(builder, " ");
        words_put_date(builder, VIEW_RECORDS_KEY_DAY, finding->night);
    }
    rows_literal(builder, " (rule ");
    rows_unsigned(builder, VIEW_RECORDS_KEY_NUMBER, finding->rule);
    rows_literal(builder, ")");
}

static bool view_records_shown_now(const view_records_subject *subject, const contracts_finding *finding) {
    int32_t today = eutime_local_day(subject->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    int32_t tonight = eutime_night(subject->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    if (finding->rule == CONTRACTS_RULE_TIMES_NOT_CONFIRMED) return finding->night < tonight;
    if (view_records_period_rule(finding->rule)) return finding->night < today;
    return true;
}

typedef struct view_records_rules_seen {
    const view_records_subject *subject;
    uint32_t rules;
} view_records_rules_seen;

static void view_records_see_rule(void *context, const contracts_finding *finding) {
    view_records_rules_seen *seen = context;
    if (finding->rule < VIEW_RECORDS_RULES && view_records_shown_now(seen->subject, finding)) seen->rules |= 1u << finding->rule;
}

uint32_t view_records_shown_rules(const view_records_subject *subject, uint32_t person, const worktime_range *range) {
    view_records_rules_seen seen = {.subject = subject, .rules = 0};
    contracts_walk walk = {.world = &subject->world, .range = *range, .person = person, .without_months = true,
                           .visit = view_records_see_rule, .context = &seen};
    contracts_walk_all(&walk);
    return seen.rules;
}
