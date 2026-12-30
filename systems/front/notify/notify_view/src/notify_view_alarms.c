#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/front/notify/notify_view/src/notify_view_glue.h"

enum { ALARM_MICROS = 1000000, ALARM_DAY_S = 86400 };

typedef struct alarm_words {
    uint8_t rule;
    uint32_t divided_by;
    const char *what;
    const char *measure;
} alarm_words;

static const alarm_words alarm_rules[] = {
    {NOTIFY_WATCH_SLOW, 1, "answers are slow", " of the last 50 requests"},
    {NOTIFY_WATCH_TURN, 1, "the program stood still", " times in an hour"},
    {NOTIFY_WATCH_OUTSIDE, 1000, "everybody waits for other services", " s in an hour"},
    {NOTIFY_WATCH_OFFLINE, 1000, "the last start took long", " s away"},
    {NOTIFY_WATCH_GROWTH, 1000000, "the event file grows fast", " MB in a day"},
    {NOTIFY_WATCH_ROOM, 1, "a table is nearly full", " % of "},
    {NOTIFY_WATCH_FAILED, 1, "requests fail", " in an hour"},
};

static const alarm_words *alarm_words_of(uint8_t rule) {
    for (size_t index = 0; index < sizeof alarm_rules / sizeof alarm_rules[0]; index++) {
        if (alarm_rules[index].rule == rule) return &alarm_rules[index];
    }
    return NULL;
}

static bool alarm_in_days(const watchbook_row *row, const notify_answered *answered) {
    const int64_t day = (row->began_us / ALARM_MICROS + ALERTS_UTC_OFFSET_S) / ALARM_DAY_S;
    return day >= answered->from_day && day <= answered->to_day;
}

static void alarm_put_end(rows *builder, const watchbook_row *row, const alarm_words *words) {
    if (row->over_us == 0) return;
    rows_literal(builder, " to ");
    notify_view_put_time(builder, row->over_us / ALARM_MICROS);
    if (!watchbook_growth_usual(row)) return;
    rows_literal(builder, " | usual now: ");
    rows_signed(builder, NOTIFY_VIEW_KEY_NUMBER, row->over_value / words->divided_by);
    rows_text(builder, NOTIFY_VIEW_KEY_TEXT, core_str_from_cstr(words->measure));
}

static void alarm_put(rows *builder, const watchbook_row *row) {
    const alarm_words *words = alarm_words_of(row->rule);
    if (words == NULL) return;
    rows_begin(builder, NOTIFY_VIEW_SHAPE_ALARM);
    rows_literal(builder, row->over_us != 0 ? "The program | over | " : "The program | open | ");
    rows_text(builder, NOTIFY_VIEW_KEY_KIND, core_str_from_cstr(words->what));
    rows_literal(builder, ": ");
    rows_signed(builder, NOTIFY_VIEW_KEY_NUMBER, row->value / words->divided_by);
    rows_text(builder, NOTIFY_VIEW_KEY_TEXT, core_str_from_cstr(words->measure));
    if (row->rule == NOTIFY_WATCH_ROOM) rows_text(builder, NOTIFY_VIEW_KEY_SUBJECT, watchbook_subject(row));
    rows_literal(builder, row->over_us != 0 ? " | from " : " | since ");
    notify_view_put_time(builder, row->began_us / ALARM_MICROS);
    alarm_put_end(builder, row, words);
    rows_literal(builder, "\n");
}

static void alarms_open(rows *builder, const notify_view_subject *subject) {
    for (uint32_t place = WATCHBOOK_OPEN; place > 0; place--) {
        const watchbook_row *row = watchbook_open_at(subject->book, place - 1u);
        if (row != NULL && alarm_in_days(row, subject->answered)) alarm_put(builder, row);
    }
}

static void alarms_over(rows *builder, const notify_view_subject *subject) {
    for (uint32_t back = 0; back < NOTIFY_VIEW_ALARMS_OVER; back++) {
        const watchbook_row *row = watchbook_past_at(subject->book, back);
        if (row == NULL) return;
        if (alarm_in_days(row, subject->answered)) alarm_put(builder, row);
    }
}

void notify_view_put_alarms(rows *builder, const notify_view_subject *subject) {
    if (subject->answered->offset != 0) return;
    if (subject->answered->show != NOTIFY_SHOW_DONE) alarms_open(builder, subject);
    if (subject->answered->show != NOTIFY_SHOW_OPEN) alarms_over(builder, subject);
}
