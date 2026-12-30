#include "apps/club/clubd/watchrules/watchrules.h"
#include "lib/base/core/narrow.h"

#include <string.h>

enum { GROWTH_BEGINS_PARTS = 8, GROWTH_USUAL_PARTS = 5, GROWTH_OVER_OF_BEGINS = 13, GROWTH_OF_BEGINS = 16 };

static const int64_t MICROS = 1000000;

_Static_assert(WATCHRULES_GROWTH_BEGINS_BYTES / GROWTH_OF_BEGINS * GROWTH_OVER_OF_BEGINS == WATCHRULES_GROWTH_OVER_BYTES,
               "growth ends at 65 MB when it begins at 80");

typedef struct rule_side {
    int64_t value;
    int64_t limit;
    bool holds;
} rule_side;

typedef struct rule_judged {
    rule_side begins;
    rule_side over;
} rule_judged;

typedef struct rule_asked {
    core_str_t subject;
    uint8_t rule;
} rule_asked;

watchrules_figure watchrules_known(int64_t value) { return (watchrules_figure){.value = value, .known = value >= 0}; }

static bool figure_known(watchrules_figure figure) { return figure.known && figure.value >= 0; }

static rule_side below(watchrules_figure figure, int64_t limit) {
    return (rule_side){.value = figure.value, .limit = limit, .holds = figure_known(figure) && figure.value < limit};
}

static rule_side at_least(watchrules_figure figure, int64_t limit) {
    return (rule_side){.value = figure.value, .limit = limit, .holds = figure_known(figure) && figure.value >= limit};
}

static rule_side above(watchrules_figure figure, int64_t limit) {
    return (rule_side){.value = figure.value, .limit = limit, .holds = figure_known(figure) && figure.value > limit};
}

static int64_t slow_allowed(int64_t requests) {
    return requests <= WATCHRULES_SLOW_SHARE ? 1 : (requests - 1) / WATCHRULES_SLOW_SHARE + 1;
}

static rule_judged judge_slow(const watchrules_figures *figures) {
    rule_judged judged = {.begins = at_least(figures->slow_of_last, WATCHRULES_SLOW_BEGINS),
                          .over = below(figures->slow_six_hours, slow_allowed(figures->requests_six_hours.value))};
    judged.begins.holds = judged.begins.holds && at_least(figures->full_days, WATCHRULES_FULL_DAYS).holds &&
                          below(figures->slow_ago_s, WATCHRULES_SLOW_LATELY_S).holds;
    judged.over.holds = judged.over.holds && figure_known(figures->requests_six_hours) && figure_known(figures->slow_of_last);
    return judged;
}

static rule_judged judge_turn(const watchrules_figures *figures) {
    return (rule_judged){.begins = at_least(figures->long_turns_hour, WATCHRULES_TURN_BEGINS), .over = below(figures->long_turns_six_hours, 1)};
}

static rule_judged judge_outside(const watchrules_figures *figures) {
    return (rule_judged){.begins = above(figures->outside_ms_hour, WATCHRULES_OUTSIDE_BEGINS_MS),
                         .over = below(figures->outside_ms_most_of_four, WATCHRULES_OUTSIDE_OVER_MS)};
}

static rule_judged judge_offline(const watchrules_figures *figures) {
    return (rule_judged){.begins = above(figures->offline_ms, WATCHRULES_OFFLINE_BEGINS_MS),
                         .over = below(figures->offline_ms, WATCHRULES_OFFLINE_OVER_MS)};
}

static int64_t open_seconds(const watchbook_row *row, int64_t now_us) {
    const int64_t micros = now_us - row->began_us;
    return (micros < 0 ? -micros : micros) / MICROS;
}

static int64_t growth_over(int64_t begins) { return begins / GROWTH_OF_BEGINS * GROWTH_OVER_OF_BEGINS; }

static int64_t growth_begins(int64_t usual) { return usual / GROWTH_USUAL_PARTS * GROWTH_BEGINS_PARTS; }

static int64_t growth_kept(const watchbook_state *book) {
    for (uint32_t back = 0; back < book->past_count; back++) {
        const watchbook_row *row = watchbook_past_at(book, back);
        if (row == NULL) break;
        if (row->rule != NOTIFY_WATCH_GROWTH) continue;
        return row->over_value >= growth_over(row->limit) ? growth_begins(row->over_value) : row->limit;
    }
    return WATCHRULES_GROWTH_BEGINS_BYTES;
}

static int64_t growth_limit(const watchbook_state *book, watchrules_figure usual) {
    const int64_t kept = growth_kept(book);
    const int64_t seen = figure_known(usual) ? growth_begins(usual.value) : 0;
    const int64_t least = seen > WATCHRULES_GROWTH_BEGINS_BYTES ? seen : WATCHRULES_GROWTH_BEGINS_BYTES;
    return kept < least ? kept : least;
}

static bool growth_usual(const watchbook_row *row, const watchrules_figures *figures, int64_t over) {
    return row != NULL && open_seconds(row, figures->now_us) >= WATCHRULES_GROWTH_USUAL_S && at_least(figures->grown_usual, over).holds;
}

static rule_judged judge_growth(const watchbook_state *book, const watchrules_figures *figures) {
    const watchbook_row *row = watchbook_find(book, NOTIFY_WATCH_GROWTH, (core_str_t){NULL, 0});
    const int64_t begins = row == NULL ? growth_limit(book, figures->grown_usual) : row->limit;
    rule_judged judged = {.begins = above(figures->grown_today, begins), .over = below(figures->grown_yesterday, growth_over(begins))};
    judged.over.holds = judged.over.holds && below(figures->grown_usual, growth_over(begins)).holds;
    if (!judged.over.holds && growth_usual(row, figures, growth_over(begins))) {
        judged.over = (rule_side){.value = figures->grown_usual.value, .limit = growth_begins(figures->grown_usual.value), .holds = true};
        judged.begins.holds = false;
    }
    judged.over.holds = judged.over.holds && figure_known(figures->grown_today);
    return judged;
}

static rule_judged judge_failed(const watchrules_figures *figures) {
    rule_judged judged = {.begins = at_least(figures->failed_hour, WATCHRULES_FAILED_BEGINS), .over = below(figures->failed_four_hours, 1)};
    const bool share = figure_known(figures->requests_hour) && figures->failed_hour.value > figures->requests_hour.value / WATCHRULES_FAILED_SHARE;
    judged.begins.holds = judged.begins.holds && share && at_least(figures->full_days, WATCHRULES_FULL_DAYS).holds;
    return judged;
}

__attribute__((noinline)) static rule_judged judge_rule(const watchbook_state *book, const watchrules_figures *figures, uint8_t rule) {
    switch (rule) {
        case NOTIFY_WATCH_SLOW: return judge_slow(figures);
        case NOTIFY_WATCH_TURN: return judge_turn(figures);
        case NOTIFY_WATCH_OUTSIDE: return judge_outside(figures);
        case NOTIFY_WATCH_OFFLINE: return judge_offline(figures);
        case NOTIFY_WATCH_GROWTH: return judge_growth(book, figures);
        case NOTIFY_WATCH_FAILED: return judge_failed(figures);
        default: return (rule_judged){0};
    }
}

static rule_judged judge_table(watchrules_figure percent) {
    return (rule_judged){.begins = at_least(percent, WATCHRULES_ROOM_BEGINS_PERCENT), .over = below(percent, WATCHRULES_ROOM_OVER_PERCENT)};
}

static uint32_t rooms_open(const watchbook_state *book) {
    uint32_t count = 0;
    for (uint32_t place = 0; place < book->open_count && place < WATCHBOOK_OPEN; place++) count += book->open[place].rule == NOTIFY_WATCH_ROOM ? 1u : 0u;
    return count;
}

static bool place_left(const watchbook_state *book, uint8_t rule) {
    return !watchbook_full(book) && (rule != NOTIFY_WATCH_ROOM || rooms_open(book) < WATCHRULES_ROOM_OPEN);
}

static bool may_end(const watchbook_row *row, int64_t now_us) { return open_seconds(row, now_us) >= WATCHRULES_OPEN_LEAST_S; }

static int64_t rule_figure(int64_t value) {
    if (value < 0) return 0;
    return value > UINT32_MAX ? UINT32_MAX : value;
}

typedef struct rule_book {
    const watchbook_state *book;
    int64_t now_us;
} rule_book;

static bool rule_changes(rule_book held, rule_asked asked, rule_judged judged, watchrules_change *change) {
    const watchbook_row *row = watchbook_find(held.book, asked.rule, asked.subject);
    const rule_side side = row != NULL ? judged.over : judged.begins;
    if (!side.holds) return false;
    if (row != NULL ? judged.begins.holds || !may_end(row, held.now_us) : !place_left(held.book, asked.rule)) return false;
    *change = (watchrules_change){
        .rule = asked.rule, .over = row != NULL, .value = rule_figure(side.value), .limit = rule_figure(side.limit), .subject = asked.subject};
    return true;
}

__attribute__((noinline)) static bool sums_change(const watchbook_state *book, const watchrules_figures *figures, watchrules_change *change) {
    if (!figures->sums_known) return false;
    for (uint8_t rule = NOTIFY_WATCH_SLOW; rule <= NOTIFY_WATCH_RULE_LAST; rule++) {
        const rule_judged judged = judge_rule(book, figures, rule);
        if (rule_changes((rule_book){book, figures->now_us}, (rule_asked){.rule = rule}, judged, change)) return true;
    }
    return false;
}

__attribute__((noinline)) static bool room_changes(const watchbook_state *book, const watchrules_figures *figures, watchrules_change *change) {
    for (size_t index = 0; index < figures->table_count; index++) {
        const watchrules_table *table = &figures->tables[index];
        if (table->name.len == 0 || table->name.len > NOTIFY_WATCH_SUBJECT_MAX) continue;
        const rule_asked asked = {.subject = table->name, .rule = NOTIFY_WATCH_ROOM};
        if (rule_changes((rule_book){book, figures->now_us}, asked, judge_table(table->percent), change)) return true;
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
        if (row->rule != NOTIFY_WATCH_ROOM || table_known(figures, watchbook_subject(row)) || !may_end(row, figures->now_us)) continue;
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
    *event = (notify_watch){.value = change->value, .limit = change->limit,
                            .subject_bytes = core_at_most_u16(change->subject.len, NOTIFY_WATCH_SUBJECT_MAX),
                            .rule = change->rule};
    memcpy(event->program, program, sizeof event->program);
    return change->over ? NOTIFY_WATCH_OVER : NOTIFY_WATCH_BEGAN;
}
