#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/attention/attention.h"

enum { TARGET_S = 3600, LIMIT_S = 5100, DECISIONS_MOST = 8, BUSY_DAYS = 5, DAYS_LEAST = 3 };

attention_rule attention_usual(void) {
    return (attention_rule){
        .target_s = TARGET_S,
        .limit_s = LIMIT_S,
        .decisions_most = DECISIONS_MOST,
        .busy_days = BUSY_DAYS,
        .days_least = DAYS_LEAST,
    };
}

attention_spent attention_on(const attention *person, uint32_t day) {
    bool held = day <= person->day && person->day - day < ATTENTION_ROWS;
    return held ? person->rows[day % ATTENTION_ROWS] : (attention_spent){0, 0};
}

static attention_load load_of(const attention_rule *rule, const attention_report *report) {
    if (report->seconds > (uint64_t)rule->limit_s * report->days) return ATTENTION_ABOVE_LIMIT;
    return report->seconds > (uint64_t)rule->target_s * report->days ? ATTENTION_ABOVE_TARGET : ATTENTION_FITS;
}

attention_report attention_week(const attention_rule *rule, const attention *person) {
    attention_report report = {.load = ATTENTION_TOO_FEW_DAYS};
    uint32_t whole = person->day - person->first_day;
    report.days = whole < ATTENTION_DAYS ? whole : ATTENTION_DAYS;
    for (uint32_t back = 1; back <= report.days; back++) {
        attention_spent spent = attention_on(person, person->day - back);
        report.seconds += spent.seconds;
        report.decisions += spent.decisions;
        if (spent.decisions > rule->decisions_most) report.busy_days++;
    }
    if (report.days > 0) report.mean_s = report.seconds / report.days;
    if (report.days < rule->days_least) return report;
    report.load = load_of(rule, &report);
    report.is_queue = report.busy_days >= rule->busy_days;
    return report;
}
