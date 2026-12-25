#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "systems/venue/calendar/calendar_view/src/calendar_view_glue.h"

enum { UPCOMING_TEXT_BYTES = 40, UPCOMING_COLUMNS = 4 };

static const rows_field calendar_view_upcoming_columns[UPCOMING_COLUMNS] = {
    {.name = "event", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_EVENT, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "title", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_TITLE, .kind = ROWS_COLUMN_WORDS},
    {.name = "day_words", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_DAY_WORDS,
     .kind = ROWS_COLUMN_WORDS},
    {.name = "start", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_START, .kind = ROWS_COLUMN_WORDS},
};

const rows_table calendar_view_upcoming_table = {.columns = calendar_view_upcoming_columns,
                                                 .shape = CALENDAR_VIEW_SHAPE_UPCOMING,
                                                 .column_count = UPCOMING_COLUMNS};

static words_span calendar_view_span(const venue_calendar_entry *entry) {
    return (words_span){.start_utc = entry->core.start_utc, .end_utc = entry->core.end_utc};
}

static void calendar_view_data_day(rows *builder, int64_t now_utc, words_span span) {
    char place[UPCOMING_TEXT_BYTES];
    char day[WORDS_DAY_BYTES];
    char clock[WORDS_CLOCK_BYTES];
    core_buf_t words;
    int32_t first = words_shown_day(span.start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    const char *near = words_near_span(span, now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    (void)core_buf_init(&words, place, sizeof place);
    if (near == NULL) {
        core_buf_put_str(&words, (core_str_t){day, words_day_text(first, day, sizeof day)});
    } else {
        core_buf_put_str(&words, core_str_from_cstr(near));
    }
    core_buf_put_str(&words, core_str_from_cstr(", "));
    core_str_t start = {clock, words_clock_text(span.start_utc, VENUE_CALENDAR_UTC_OFFSET_S, clock, sizeof clock)};
    core_buf_put_str(&words, start);
    rows_text_data(builder, CALENDAR_VIEW_KEY_DAY_WORDS, core_buf_str(&words));
    rows_text_data(builder, CALENDAR_VIEW_KEY_START, start);
}

static void calendar_view_put_upcoming_row(rows *builder, int64_t now_utc, const venue_calendar_entry *entry) {
    char uuid[WORDS_UUID_BYTES];
    core_str_t name = calendar_view_padded(entry->name, sizeof entry->name);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_UPCOMING);
    size_t length = words_uuid_text(entry->core.event_id, uuid, sizeof uuid);
    rows_text_data(builder, CALENDAR_VIEW_KEY_EVENT, (core_str_t){uuid, length});
    rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE, name.len == 0 ? core_str_from_cstr("(no name)") : name);
    calendar_view_data_day(builder, now_utc, calendar_view_span(entry));
}

static bool calendar_view_day_asked(const calendar_view_upcoming_read *read, const venue_calendar_entry *entry) {
    words_span span = calendar_view_span(entry);
    int32_t shown = words_shown_day(read->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    bool this_day = words_span_day(span, read->now_utc, VENUE_CALENDAR_UTC_OFFSET_S) == shown;
    if (read->days == CALENDAR_VIEW_EVERY_DAY) return true;
    return span.end_utc > read->now_utc && this_day == (read->days == CALENDAR_VIEW_THIS_DAY);
}

static void calendar_view_fill_upcoming_rows(rows *builder, const void *asked) {
    const calendar_view_upcoming_read *read = asked;
    venue_calendar_filter filter = {.now_utc = read->now_utc, .brand = read->brand};
    size_t total = venue_calendar_upcoming(read->calendar, &filter, read->scratch->events, CALENDAR_VIEW_EVENTS_CAP);
    size_t asked_for = 0;
    for (size_t index = 0; index < total; index++) {
        if (!calendar_view_day_asked(read, read->scratch->events[index])) continue;
        if (asked_for < read->rows) calendar_view_put_upcoming_row(builder, read->now_utc, read->scratch->events[index]);
        asked_for++;
    }
    rows_rest(builder, CALENDAR_VIEW_SHAPE_UPCOMING, asked_for > read->rows ? asked_for - read->rows : 0);
}

bool calendar_view_upcoming_collect(const calendar_view_upcoming_read *read, unsigned char *place, uint32_t capacity,
                                    uint32_t *bytes) {
    if (bytes != NULL) *bytes = 0;
    if (read == NULL || read->calendar == NULL || read->scratch == NULL) return false;
    if (read->rows < 1u || read->rows > CALENDAR_VIEW_LIMIT_MAX || read->days > CALENDAR_VIEW_LATER_DAYS) return false;
    rows_reply reply = {.fill = calendar_view_fill_upcoming_rows, .subject = read};
    return rows_collect(&reply, place, capacity, bytes);
}
