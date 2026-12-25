#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/calendar/calendar_view/src/calendar_view_glue.h"

enum { UPCOMING_TEXT_BYTES = 40, UPCOMING_COLUMNS = 5 };

static const rows_field calendar_view_upcoming_columns[UPCOMING_COLUMNS] = {
    {.name = "event", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_EVENT, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "title", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_TITLE, .kind = ROWS_COLUMN_WORDS},
    {.name = "day_words", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_DAY_WORDS,
     .kind = ROWS_COLUMN_WORDS},
    {.name = "start", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_START, .kind = ROWS_COLUMN_WORDS},
    {.name = "id", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY},
};

const rows_table calendar_view_upcoming_table = {.columns = calendar_view_upcoming_columns,
                                                 .shape = CALENDAR_VIEW_SHAPE_UPCOMING,
                                                 .column_count = UPCOMING_COLUMNS};

static words_span calendar_view_span(const venue_calendar_entry *entry) {
    return (words_span){.start_utc = entry->core.start_utc, .end_utc = entry->core.end_utc};
}

static void calendar_view_data_start(rows *builder, int64_t now_utc, words_span span, core_str_t start) {
    char place[UPCOMING_TEXT_BYTES];
    core_buf_t words;
    int32_t first = words_shown_day(span.start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    bool before = first < words_span_day(span, now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    (void)core_buf_init(&words, place, sizeof place);
    core_buf_put_str(&words, core_str_from_cstr(before ? "since " : ""));
    core_buf_put_str(&words, start);
    rows_text_data(builder, CALENDAR_VIEW_KEY_START, core_buf_str(&words));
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
    calendar_view_data_start(builder, now_utc, span, start);
}

static void calendar_view_put_upcoming_row(rows *builder, int64_t now_utc, const venue_calendar_entry *entry) {
    char uuid[WORDS_UUID_BYTES];
    core_str_t name = calendar_view_padded(entry->name, sizeof entry->name);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_UPCOMING);
    size_t length = words_uuid_text(entry->core.event_id, uuid, sizeof uuid);
    rows_text_data(builder, CALENDAR_VIEW_KEY_EVENT, (core_str_t){uuid, length});
    rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE, name.len == 0 ? core_str_from_cstr("(no name)") : name);
    calendar_view_data_day(builder, now_utc, calendar_view_span(entry));
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, (core_str_t){uuid, length});
}

static bool calendar_view_day_asked(const calendar_view_upcoming_read *read, const venue_calendar_entry *entry) {
    words_span span = calendar_view_span(entry);
    int32_t shown = words_shown_day(read->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    bool this_day = words_span_day(span, read->now_utc, VENUE_CALENDAR_UTC_OFFSET_S) == shown;
    if (read->days == CALENDAR_VIEW_EVERY_DAY) return true;
    return span.end_utc > read->now_utc && this_day == (read->days == CALENDAR_VIEW_THIS_DAY);
}

static size_t calendar_view_asked_nights(const calendar_view_upcoming_read *read) {
    const venue_calendar_entry **events = read->scratch->events;
    venue_calendar_filter filter = {.now_utc = read->now_utc, .brand = read->brand};
    size_t total = venue_calendar_upcoming(read->calendar, &filter, events, CALENDAR_VIEW_EVENTS_CAP);
    size_t kept = 0;
    for (size_t index = 0; index < total; index++) {
        if (!calendar_view_day_asked(read, events[index])) continue;
        events[kept] = events[index];
        kept++;
    }
    return kept;
}

static void calendar_view_fill_upcoming_rows(rows *builder, const void *asked) {
    const calendar_view_upcoming_read *read = asked;
    size_t total = calendar_view_asked_nights(read);
    size_t first = read->before < total ? read->before : total;
    size_t shown = total - first < read->rows ? total - first : read->rows;
    for (size_t index = first; index < first + shown; index++) {
        calendar_view_put_upcoming_row(builder, read->now_utc, read->scratch->events[index]);
    }
    rows_rest(builder, CALENDAR_VIEW_SHAPE_UPCOMING, total - first - shown);
}

static bool calendar_view_read_whole(const calendar_view_upcoming_read *read) {
    return read != NULL && read->calendar != NULL && read->scratch != NULL && read->days <= CALENDAR_VIEW_LATER_DAYS;
}

bool calendar_view_upcoming_collect(const calendar_view_upcoming_read *read, unsigned char *place, uint32_t capacity,
                                    uint32_t *bytes) {
    if (bytes != NULL) *bytes = 0;
    if (!calendar_view_read_whole(read) || read->rows < 1u || read->rows > CALENDAR_VIEW_LIMIT_MAX) return false;
    rows_reply reply = {.fill = calendar_view_fill_upcoming_rows, .subject = read};
    return rows_collect(&reply, place, capacity, bytes);
}

bool calendar_view_upcoming_before(const calendar_view_upcoming_read *read, core_str_t after, uint32_t *before) {
    char uuid[WORDS_UUID_BYTES];
    if (before == NULL) return false;
    *before = 0;
    if (!calendar_view_read_whole(read)) return false;
    uint32_t total = calendar_view_asked_nights(read) & UINT32_MAX;
    for (uint32_t index = 0; index + 1u < total; index++) {
        size_t length = words_uuid_text(read->scratch->events[index]->core.event_id, uuid, sizeof uuid);
        if (!core_str_eq((core_str_t){uuid, length}, after)) continue;
        *before = index + 1u;
        return true;
    }
    return false;
}

bool calendar_view_evening_over(const calendar_view_upcoming_read *read) {
    if (!calendar_view_read_whole(read)) return false;
    const venue_calendar_entry **events = read->scratch->events;
    int32_t shown = words_shown_day(read->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    venue_calendar_filter filter = {.now_utc = eutime_local_to_utc(shown, WORDS_NIGHT_OVER_S, VENUE_CALENDAR_UTC_OFFSET_S), .brand = read->brand};
    size_t total = venue_calendar_upcoming(read->calendar, &filter, events, CALENDAR_VIEW_EVENTS_CAP);
    for (size_t index = 0; index < total; index++) {
        words_span span = calendar_view_span(events[index]);
        if (span.end_utc <= read->now_utc && words_shown_day(span.start_utc, VENUE_CALENDAR_UTC_OFFSET_S) == shown) return true;
    }
    return false;
}
