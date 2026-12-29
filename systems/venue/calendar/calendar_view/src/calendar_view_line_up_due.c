#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/calendar/calendar_view/src/calendar_view_glue.h"

enum { LINE_UP_DUE_COLUMNS = 2 };

static const rows_field calendar_view_line_up_due_columns[LINE_UP_DUE_COLUMNS] = {
    {.name = "id", .shape = CALENDAR_VIEW_SHAPE_LINE_UP_DUE, .key = CALENDAR_VIEW_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .fact = "The event that has no line-up yet"},
    {.name = "night_day", .shape = CALENDAR_VIEW_SHAPE_LINE_UP_DUE, .key = CALENDAR_VIEW_KEY_NIGHT_DAY, .kind = ROWS_COLUMN_DAY,
     .label = "Night", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "The day of its start, at most 7 days from now"},
};

const rows_table calendar_view_line_up_due_table = {
    .columns = calendar_view_line_up_due_columns,
    .shape = CALENDAR_VIEW_SHAPE_LINE_UP_DUE,
    .column_count = LINE_UP_DUE_COLUMNS,
};

static bool calendar_view_line_up_due_soon(int64_t start_utc, int64_t now_utc) {
    if (start_utc <= now_utc) return true;
    if (now_utc > INT64_MAX - CALENDAR_VIEW_LINE_UP_WAIT_S) return true;
    return start_utc <= now_utc + CALENDAR_VIEW_LINE_UP_WAIT_S;
}

static bool calendar_view_line_up_due_event(const calendar_view_line_up_due_read *read,
                                            const venue_calendar_entry *entry) {
    if (entry->core.status != VENUE_CALENDAR_STATUS_PUBLISHED) return false;
    if (entry->core.end_utc <= read->now_utc) return false;
    if (!calendar_view_line_up_due_soon(entry->core.start_utc, read->now_utc)) return false;
    return venue_calendar_content_djs(read->content, entry->core.event_id, read->scratch->djs,
                                      CALENDAR_DJS_COUNT_MAX) == 0u;
}

static void calendar_view_line_up_due_put(rows *builder, const venue_calendar_entry *entry) {
    char uuid[WORDS_UUID_BYTES];
    size_t length = words_uuid_text(entry->core.event_id, uuid, sizeof uuid);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_LINE_UP_DUE);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, (core_str_t){uuid, length});
    calendar_view_fact_day(builder, CALENDAR_VIEW_KEY_NIGHT_DAY, words_shown_day(entry->core.start_utc, VENUE_CALENDAR_UTC_OFFSET_S));
}

static void calendar_view_line_up_due_fill(rows *builder, const void *asked) {
    const calendar_view_line_up_due_read *read = asked;
    const venue_calendar_entry **events = read->scratch->events;
    venue_calendar_filter filter = {.now_utc = read->now_utc, .brand = 0};
    size_t total = venue_calendar_upcoming(read->calendar, &filter, events, CALENDAR_VIEW_EVENTS_CAP);
    size_t matched = 0;
    size_t shown = 0;
    for (size_t index = 0; index < total; index++) {
        if (!calendar_view_line_up_due_event(read, events[index])) continue;
        if (shown < CALENDAR_VIEW_LINE_UP_DUE_MAX) {
            calendar_view_line_up_due_put(builder, events[index]);
            shown++;
        }
        matched++;
    }
    rows_rest(builder, CALENDAR_VIEW_SHAPE_LINE_UP_DUE, matched - shown);
}

static bool calendar_view_line_up_due_ready(const calendar_view_line_up_due_read *read) {
    return read != NULL && read->calendar != NULL && read->content != NULL && read->scratch != NULL;
}

bool calendar_view_line_up_due_collect(const calendar_view_line_up_due_read *read, unsigned char *place,
                                       uint32_t capacity, uint32_t *bytes) {
    if (bytes != NULL) *bytes = 0;
    if (!calendar_view_line_up_due_ready(read)) return false;
    rows_reply reply = {.fill = calendar_view_line_up_due_fill, .subject = read};
    return rows_collect(&reply, place, capacity, bytes);
}
