#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/calendar/calendar_view/src/calendar_view_glue.h"

enum { FACTS_DAY_SECONDS = 86400, FACTS_DAYS_IN_WEEK = 7, FACTS_THURSDAY_OFFSET = 3, FACTS_YEAR_BYTES = 4 };

void calendar_view_fact_day(rows *builder, uint8_t key, int64_t day) {
    if (day >= WORDS_FIRST_DAY && day <= WORDS_LAST_DAY) rows_unsigned_data(builder, key, (uint64_t)day);
}

void calendar_view_fact_moment(rows *builder, uint8_t key, int64_t utc) {
    if (utc >= 0 && utc / FACTS_DAY_SECONDS < WORDS_LAST_DAY) rows_unsigned_data(builder, key, (uint64_t)utc);
}

void calendar_view_fact_kind(rows *builder, uint8_t kind) {
    static const char *const words[] = {"", "party", "social", "class"};
    if (kind > 0 && kind < sizeof words / sizeof words[0]) rows_text_data(builder, CALENDAR_VIEW_KEY_KIND, core_str_from_cstr(words[kind]));
}

void calendar_view_fact_title(rows *builder, const venue_calendar_entry *entry) {
    if (entry->name[0] == '\0') return;
    calendar_view_title title = calendar_view_name(entry);
    rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE, (core_str_t){title.bytes, title.len});
    calendar_view_shorten(&title);
    rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE_SHORT, (core_str_t){title.bytes, title.len});
}

static const char *facts_near(int64_t start_utc, int32_t day, int32_t shown) {
    int32_t night = words_shown_day(start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    if (day == shown + 1) return "tomorrow";
    if (day != shown) return "other";
    return start_utc < eutime_local_to_utc(night, WORDS_EVENING_FROM_S, VENUE_CALENDAR_UTC_OFFSET_S) ? "today" : "tonight";
}

static uint8_t facts_week_of(int64_t day, int64_t shown) {
    int64_t monday = shown - (shown + FACTS_THURSDAY_OFFSET) % FACTS_DAYS_IN_WEEK;
    if (day < monday) return CALENDAR_VIEW_WEEK_BEFORE;
    if (day < monday + FACTS_DAYS_IN_WEEK) return CALENDAR_VIEW_WEEK_THIS;
    return day < monday + FACTS_DAYS_IN_WEEK + FACTS_DAYS_IN_WEEK ? CALENDAR_VIEW_WEEK_NEXT : CALENDAR_VIEW_WEEK_LATER;
}

static uint8_t facts_put_week(rows *builder, int32_t day, int32_t shown, uint8_t last_week) {
    static const char *const words[] = {"", "before", "this", "next", "later"};
    uint8_t week = facts_week_of(day, shown < WORDS_FIRST_DAY ? WORDS_FIRST_DAY : shown);
    rows_text_data(builder, CALENDAR_VIEW_KEY_WEEK, core_str_from_cstr(words[week]));
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_WEEK_FIRST, week != last_week);
    return week;
}

static bool facts_other_year(int32_t night, int32_t shown) {
    char one[WORDS_DATE_BYTES];
    char other[WORDS_DATE_BYTES];
    bool written = words_date_text(night, one, sizeof one) == WORDS_DATE_BYTES && words_date_text(shown, other, sizeof other) == WORDS_DATE_BYTES;
    return written && memcmp(one, other, FACTS_YEAR_BYTES) != 0;
}

static void facts_put_times(rows *builder, words_span span, int64_t now_utc) {
    int32_t shown = words_shown_day(now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    int32_t night = words_shown_day(span.start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    int32_t day = words_span_day(span, now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    calendar_view_fact_day(builder, CALENDAR_VIEW_KEY_NIGHT_DAY, night);
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_OTHER_YEAR, facts_other_year(night, shown));
    calendar_view_fact_moment(builder, CALENDAR_VIEW_KEY_START_AT, span.start_utc);
    calendar_view_fact_moment(builder, CALENDAR_VIEW_KEY_END_AT, span.end_utc);
    rows_text_data(builder, CALENDAR_VIEW_KEY_NEAR, core_str_from_cstr(facts_near(span.start_utc, day, shown)));
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_RUNNING, span.start_utc <= now_utc && now_utc < span.end_utc);
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_FROM_BEFORE, night < day);
}

uint8_t calendar_view_upcoming_facts(rows *builder, const calendar_view_upcoming_read *read, const venue_calendar_entry *entry,
                                     uint8_t last_week) {
    char uuid[WORDS_UUID_BYTES];
    words_span span = {.start_utc = entry->core.start_utc, .end_utc = entry->core.end_utc};
    core_str_t series = venue_calendar_series_name(read->calendar, entry->series);
    size_t length = words_uuid_text(entry->core.event_id, uuid, sizeof uuid);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, (core_str_t){uuid, length});
    calendar_view_fact_title(builder, entry);
    facts_put_times(builder, span, read->now_utc);
    uint8_t week = facts_put_week(builder, words_span_day(span, read->now_utc, VENUE_CALENDAR_UTC_OFFSET_S),
                                  words_shown_day(read->now_utc, VENUE_CALENDAR_UTC_OFFSET_S), last_week);
    calendar_view_fact_kind(builder, entry->core.kind);
    if (series.len > 0) rows_text_data(builder, CALENDAR_VIEW_KEY_SERIES, series);
    calendar_view_fact_state(builder, &entry->core);
    calendar_view_data_link(builder, CALENDAR_VIEW_KEY_TO_NIGHT, words_shown_day(span.start_utc, VENUE_CALENDAR_UTC_OFFSET_S));
    return week;
}
