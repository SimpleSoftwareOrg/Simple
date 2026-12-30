#include "apps/club/clubd/watchrules/watchrules.h"

#include <string.h>

typedef struct rule_judged {
    int64_t value;
    int64_t begins_at;
    int64_t over_at;
    bool begins;
    bool over;
} rule_judged;

typedef struct rule_asked {
    core_str_t subject;
    uint8_t rule;
} rule_asked;

static rule_judged judge_slow(const watchrules_figures *figures) {
    const bool lately = figures->slow_ago_s >= 0 && figures->slow_ago_s < WATCHRULES_SUMS_DAY_S;
    return (rule_judged){.value = figures->slow_of_last, .begins_at = WATCHRULES_SLOW_BEGINS,
                         .begins = lately && figures->full_days >= WATCHRULES_FULL_DAYS && figures->slow_of_last >= WATCHRULES_SLOW_BEGINS,
                         .over = !lately || figures->slow_of_last == 0u};
}

static rule_judged judge_turn(const watchrules_figures *figures) {
    return (rule_judged){.value = figures->long_turns_hour, .begins_at = WATCHRULES_TURN_BEGINS,
                         .begins = figures->long_turns_hour >= WATCHRULES_TURN_BEGINS, .over = figures->long_turns_six_hours == 0u};
}

static rule_judged judge_outside(const watchrules_figures *figures) {
    return (rule_judged){.value = figures->outside_ms_hour, .begins_at = WATCHRULES_OUTSIDE_BEGINS_MS, .over_at = WATCHRULES_OUTSIDE_OVER_MS,
                         .begins = figures->outside_ms_hour > WATCHRULES_OUTSIDE_BEGINS_MS,
                         .over = figures->outside_ms_most_of_four < WATCHRULES_OUTSIDE_OVER_MS};
}

static rule_judged judge_offline(const watchrules_figures *figures) {
    return (rule_judged){.value = figures->offline_ms, .begins_at = WATCHRULES_OFFLINE_BEGINS_MS, .over_at = WATCHRULES_OFFLINE_OVER_MS,
                         .begins = figures->offline_ms > WATCHRULES_OFFLINE_BEGINS_MS,
                         .over = figures->offline_ms >= 0 && figures->offline_ms < WATCHRULES_OFFLINE_OVER_MS};
}

static rule_judged judge_growth(const watchrules_figures *figures) {
    const bool much = figures->grown_today > WATCHRULES_GROWTH_BEGINS_BYTES;
    return (rule_judged){.value = figures->grown_today, .begins_at = WATCHRULES_GROWTH_BEGINS_BYTES, .over_at = WATCHRULES_GROWTH_OVER_BYTES,
                         .begins = much,
                         .over = !much && figures->grown_yesterday >= 0 && figures->grown_yesterday < WATCHRULES_GROWTH_OVER_BYTES};
}

static rule_judged judge_failed(const watchrules_figures *figures) {
    const bool share = (uint64_t)figures->failed_hour * WATCHRULES_FAILED_SHARE > figures->requests_hour;
    return (rule_judged){.value = figures->failed_hour, .begins_at = WATCHRULES_FAILED_BEGINS,
                         .begins = share && figures->full_days >= WATCHRULES_FULL_DAYS && figures->failed_hour >= WATCHRULES_FAILED_BEGINS,
                         .over = figures->failed_four_hours == 0u};
}

static rule_judged judge_rule(const watchrules_figures *figures, uint8_t rule) {
    switch (rule) {
        case NOTIFY_WATCH_SLOW: return judge_slow(figures);
        case NOTIFY_WATCH_TURN: return judge_turn(figures);
        case NOTIFY_WATCH_OUTSIDE: return judge_outside(figures);
        case NOTIFY_WATCH_OFFLINE: return judge_offline(figures);
        case NOTIFY_WATCH_GROWTH: return judge_growth(figures);
        case NOTIFY_WATCH_FAILED: return judge_failed(figures);
        default: return (rule_judged){0};
    }
}

static rule_judged judge_table(uint32_t percent) {
    return (rule_judged){.value = percent, .begins_at = WATCHRULES_ROOM_BEGINS_PERCENT, .over_at = WATCHRULES_ROOM_OVER_PERCENT,
                         .begins = percent >= WATCHRULES_ROOM_BEGINS_PERCENT, .over = percent < WATCHRULES_ROOM_OVER_PERCENT};
}

static int64_t rule_figure(int64_t value) {
    if (value < 0) return 0;
    return value > UINT32_MAX ? UINT32_MAX : value;
}

static bool rule_changes(const watchbook_state *book, rule_asked asked, rule_judged judged, watchrules_change *change) {
    const bool open = watchbook_find(book, asked.rule, asked.subject) != NULL;
    if (open ? !judged.over || judged.begins : !judged.begins || watchbook_full(book)) return false;
    *change = (watchrules_change){.rule = asked.rule, .over = open, .value = rule_figure(judged.value),
                                  .limit = open ? judged.over_at : judged.begins_at, .subject = asked.subject};
    return true;
}

static bool sums_change(const watchbook_state *book, const watchrules_figures *figures, watchrules_change *change) {
    if (!figures->sums_known) return false;
    for (uint8_t rule = NOTIFY_WATCH_SLOW; rule <= NOTIFY_WATCH_RULE_LAST; rule++) {
        if (rule_changes(book, (rule_asked){.rule = rule}, judge_rule(figures, rule), change)) return true;
    }
    return false;
}

static bool room_changes(const watchbook_state *book, const watchrules_figures *figures, watchrules_change *change) {
    for (size_t index = 0; index < figures->table_count; index++) {
        const watchrules_table *table = &figures->tables[index];
        if (table->name.len == 0 || table->name.len > NOTIFY_WATCH_SUBJECT_MAX) continue;
        const rule_asked asked = {.subject = table->name, .rule = NOTIFY_WATCH_ROOM};
        if (rule_changes(book, asked, judge_table(table->percent), change)) return true;
    }
    return false;
}

static bool table_known(const watchrules_figures *figures, core_str_t name) {
    for (size_t index = 0; index < figures->table_count; index++) {
        if (core_str_eq(figures->tables[index].name, name)) return true;
    }
    return false;
}

static bool room_gone(const watchbook_state *book, const watchrules_figures *figures, watchrules_change *change) {
    if (figures->table_count == 0) return false;
    for (uint32_t place = 0; place < book->open_count; place++) {
        const watchbook_row *row = watchbook_open_at(book, place);
        if (row == NULL) return false;
        if (row->rule != NOTIFY_WATCH_ROOM || table_known(figures, watchbook_subject(row))) continue;
        *change = (watchrules_change){.rule = NOTIFY_WATCH_ROOM, .over = true, .limit = WATCHRULES_ROOM_OVER_PERCENT, .subject = watchbook_subject(row)};
        return true;
    }
    return false;
}

bool watchrules_next(const watchbook_state *book, const watchrules_figures *figures, watchrules_change *change) {
    if (book == NULL || figures == NULL || change == NULL) return false;
    return sums_change(book, figures, change) || room_gone(book, figures, change) || room_changes(book, figures, change);
}

uint16_t watchrules_event(const watchrules_change *change, const uint8_t program[NOTIFY_WATCH_PROGRAM_BYTES], notify_watch *event) {
    *event = (notify_watch){.value = change->value, .limit = change->limit, .subject_bytes = change->subject.len & UINT16_MAX, .rule = change->rule};
    memcpy(event->program, program, sizeof event->program);
    return change->over ? NOTIFY_WATCH_OVER : NOTIFY_WATCH_BEGAN;
}
