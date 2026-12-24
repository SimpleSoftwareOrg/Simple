#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/calendar/calendar_view/src/calendar_view_glue.h"

enum { UPCOMING_TEXT_BYTES = 40, UPCOMING_COLUMNS = 3 };

static const rows_field calendar_view_upcoming_columns[UPCOMING_COLUMNS] = {
    {.name = "event", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_EVENT, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "title", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_TITLE, .kind = ROWS_COLUMN_WORDS},
    {.name = "day_words", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_DAY_WORDS,
     .kind = ROWS_COLUMN_WORDS},
};

const rows_table calendar_view_upcoming_table = {.columns = calendar_view_upcoming_columns,
                                                 .shape = CALENDAR_VIEW_SHAPE_UPCOMING,
                                                 .column_count = UPCOMING_COLUMNS};

static void calendar_view_data_day(rows *builder, int64_t now_utc, int64_t start_utc) {
    char place[UPCOMING_TEXT_BYTES];
    char day[WORDS_DAY_BYTES];
    char clock[WORDS_CLOCK_BYTES];
    core_buf_t words;
    int32_t night = eutime_night(start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    const char *near = words_near_day(night, eutime_night(now_utc, VENUE_CALENDAR_UTC_OFFSET_S));
    (void)core_buf_init(&words, place, sizeof place);
    if (near == NULL) {
        core_buf_put_str(&words, (core_str_t){day, words_day_text(night, day, sizeof day)});
    } else {
        core_buf_put_str(&words, core_str_from_cstr(near));
    }
    core_buf_put_str(&words, core_str_from_cstr(", "));
    core_buf_put_str(&words, (core_str_t){clock, words_clock_text(start_utc, VENUE_CALENDAR_UTC_OFFSET_S, clock, sizeof clock)});
    rows_text_data(builder, CALENDAR_VIEW_KEY_DAY_WORDS, core_buf_str(&words));
}

static void calendar_view_put_upcoming_row(rows *builder, int64_t now_utc, const venue_calendar_entry *entry) {
    char uuid[WORDS_UUID_BYTES];
    core_str_t name = calendar_view_padded(entry->name, sizeof entry->name);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_UPCOMING);
    size_t length = words_uuid_text(entry->core.event_id, uuid, sizeof uuid);
    rows_text_data(builder, CALENDAR_VIEW_KEY_EVENT, (core_str_t){uuid, length});
    rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE, name.len == 0 ? core_str_from_cstr("(no name)") : name);
    calendar_view_data_day(builder, now_utc, entry->core.start_utc);
}

static void calendar_view_fill_upcoming_rows(rows *builder, const void *asked) {
    const calendar_view_upcoming_read *read = asked;
    venue_calendar_filter filter = {.now_utc = read->now_utc, .brand = read->brand};
    size_t total = venue_calendar_upcoming(read->calendar, &filter, read->scratch->events, CALENDAR_VIEW_EVENTS_CAP);
    size_t shown = total < read->rows ? total : read->rows;
    for (size_t index = 0; index < shown; index++) {
        calendar_view_put_upcoming_row(builder, read->now_utc, read->scratch->events[index]);
    }
    rows_rest(builder, CALENDAR_VIEW_SHAPE_UPCOMING, total - shown);
}

bool calendar_view_upcoming_collect(const calendar_view_upcoming_read *read, unsigned char *place, uint32_t capacity,
                                    uint32_t *bytes) {
    if (bytes != NULL) *bytes = 0;
    if (read == NULL || read->calendar == NULL || read->scratch == NULL) return false;
    if (read->rows < 1u || read->rows > CALENDAR_VIEW_LIMIT_MAX) return false;
    rows_reply reply = {.fill = calendar_view_fill_upcoming_rows, .subject = read};
    return rows_collect(&reply, place, capacity, bytes);
}
