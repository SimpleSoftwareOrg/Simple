#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/calendar/calendar_view/src/calendar_view_glue.h"

enum { UPCOMING_TEXT_BYTES = 40, UPCOMING_COLUMNS = 27, UPCOMING_LISTS = 3, UPCOMING_LINK_BYTES = 24 };
enum { UPCOMING_DAY_SECONDS = 86400, UPCOMING_MINUTE_SECONDS = 60 };
enum { UPCOMING_DRAFT = 0, UPCOMING_PUBLISHED = 1, UPCOMING_COMPLETED = 2, UPCOMING_CANCELLED = 3, UPCOMING_HIDDEN = 4 };
enum {
    UPCOMING_GROUP_NONE = 0,
    UPCOMING_GROUP_THIS_WEEK = 1,
    UPCOMING_GROUP_NEXT_WEEK = 2,
    UPCOMING_GROUP_LATER = 3,
    UPCOMING_DAYS_IN_WEEK = 7,
    UPCOMING_THURSDAY_OFFSET = 3,
    UPCOMING_MONTH_TAIL = 4,
    UPCOMING_YEAR_BYTES = 4,
    UPCOMING_SUNDAY_INDEX = 6
};

typedef struct calendar_view_state_word {
    const char *word;
    const char *words;
} calendar_view_state_word;

typedef struct upcoming_last {
    uint8_t group;
    uint8_t week;
} upcoming_last;

static const calendar_view_state_word calendar_view_states[] = {
    [UPCOMING_DRAFT] = {"draft", "Draft, not public"},
    [UPCOMING_PUBLISHED] = {"open", ""},
    [UPCOMING_COMPLETED] = {"completed", "Over"},
    [UPCOMING_CANCELLED] = {"cancelled", "Cancelled"},
    [UPCOMING_HIDDEN] = {"hidden", "Not public"},
};

static const calendar_view_state_word calendar_view_state_sold_out = {"sold_out", "Sold out"};

static const rows_field calendar_view_upcoming_columns[UPCOMING_COLUMNS] = {
    {.name = "id", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "The event"},
    {.name = "title", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .label = "Event", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "Its name"},
    {.name = "title_short", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_TITLE_SHORT, .kind = ROWS_COLUMN_WORDS,
     .label = "Event", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "Its name, cut after a word at 40 letters"},
    {.name = "night_day", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_NIGHT_DAY, .kind = ROWS_COLUMN_DAY,
     .label = "Night", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "The day of its start; a day lasts from 07:00 to 07:00"},
    {.name = "start_at", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_START_AT, .kind = ROWS_COLUMN_MOMENT,
     .label = "Begins", .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN,
     .fact = "When it begins"},
    {.name = "end_at", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_END_AT, .kind = ROWS_COLUMN_MOMENT,
     .label = "Ends", .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN,
     .fact = "When it ends"},
    {.name = "near", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_NEAR, .kind = ROWS_COLUMN_STATE,
     .label = "Near", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .states = "tonight today tomorrow other",
     .fact = "How near it is; while it runs it is of today, today begins before 18:00, tonight later"},
    {.name = "running", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_RUNNING, .kind = ROWS_COLUMN_SWITCH,
     .label = "Running", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "It has begun and is not over"},
    {.name = "from_before", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_FROM_BEFORE, .kind = ROWS_COLUMN_SWITCH,
     .label = "Since before", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "It is running and began on an earlier day than today"},
    {.name = "week", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_WEEK, .kind = ROWS_COLUMN_STATE,
     .label = "Week", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .states = "this next later before",
     .fact = "Its calendar week seen from today, Monday to Sunday"},
    {.name = "week_first", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_WEEK_FIRST, .kind = ROWS_COLUMN_SWITCH,
     .label = "New week", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "It is the first of its week in this list"},
    {.name = "kind", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_KIND, .kind = ROWS_COLUMN_STATE,
     .label = "Kind", .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .states = "party social class",
     .fact = "What it is; not known: nobody entered it"},
    {.name = "series", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_SERIES, .kind = ROWS_COLUMN_WORDS,
     .label = "Series", .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN,
     .fact = "The name of its series; not known: it belongs to none"},
    {.name = "state", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_STATE, .kind = ROWS_COLUMN_STATE,
     .label = "State", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .states = "draft open completed cancelled hidden sold_out",
     .fact = "Open is published and has tickets, hidden is not public"},
    {.name = "to_night", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_TO_NIGHT, .kind = ROWS_COLUMN_LINK,
     .label = "Open", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night",
     .fact = "The page of its night"},
    {.name = "event", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_EVENT, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "day_words", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_DAY_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "When", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "start", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_START, .kind = ROWS_COLUMN_WORDS,
     .label = "From", .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN},
    {.name = "night", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_NIGHT, .kind = ROWS_COLUMN_DAY,
     .label = "Night", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "end", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_END, .kind = ROWS_COLUMN_CLOCK,
     .label = "To", .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN},
    {.name = "state_words", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_STATE_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Status", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "to", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_TO, .kind = ROWS_COLUMN_LINK,
     .label = "Open", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "day_short", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_DAY_SHORT, .kind = ROWS_COLUMN_WORDS,
     .label = "Day", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "end_words", .shape = CALENDAR_VIEW_SHAPE_UPCOMING, .key = CALENDAR_VIEW_KEY_END_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Starts or status", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = CALENDAR_VIEW_SHAPE_UPCOMING_THIS_WEEK, .key = CALENDAR_VIEW_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Week", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = CALENDAR_VIEW_SHAPE_UPCOMING_NEXT_WEEK, .key = CALENDAR_VIEW_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Week", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = CALENDAR_VIEW_SHAPE_UPCOMING_LATER, .key = CALENDAR_VIEW_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Week", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
};

static const rows_list calendar_view_upcoming_lists[UPCOMING_LISTS] = {
    {.name = "begins_this", .shape = CALENDAR_VIEW_SHAPE_UPCOMING_THIS_WEEK, .parent = CALENDAR_VIEW_SHAPE_UPCOMING},
    {.name = "begins_next", .shape = CALENDAR_VIEW_SHAPE_UPCOMING_NEXT_WEEK, .parent = CALENDAR_VIEW_SHAPE_UPCOMING},
    {.name = "begins_later", .shape = CALENDAR_VIEW_SHAPE_UPCOMING_LATER, .parent = CALENDAR_VIEW_SHAPE_UPCOMING},
};

const rows_table calendar_view_upcoming_table = {.columns = calendar_view_upcoming_columns,
                                                 .lists = calendar_view_upcoming_lists,
                                                 .shape = CALENDAR_VIEW_SHAPE_UPCOMING,
                                                 .column_count = UPCOMING_COLUMNS,
                                                 .list_count = UPCOMING_LISTS};

void calendar_view_data_minutes(rows *builder, uint8_t key, int64_t utc) {
    int64_t local = utc + eutime_offset_s(utc, VENUE_CALENDAR_UTC_OFFSET_S);
    int64_t second = (local % UPCOMING_DAY_SECONDS + UPCOMING_DAY_SECONDS) % UPCOMING_DAY_SECONDS;
    rows_unsigned_data(builder, key, (uint64_t)second / UPCOMING_MINUTE_SECONDS);
}

void calendar_view_data_kind(rows *builder, uint8_t kind) {
    static const char *const words[] = {"", "Party", "Social", "Class"};
    const char *word = kind < sizeof words / sizeof words[0] ? words[kind] : "";
    rows_text_data(builder, CALENDAR_VIEW_KEY_KIND, core_str_from_cstr(word));
}

static const calendar_view_state_word *calendar_view_state_of(const calendar_event_set *core) {
    size_t known = sizeof calendar_view_states / sizeof calendar_view_states[0];
    if (core->status >= known) return &calendar_view_states[UPCOMING_DRAFT];
    if (core->status == UPCOMING_PUBLISHED && (core->flags & 1u) != 0u) return &calendar_view_state_sold_out;
    return &calendar_view_states[core->status];
}

void calendar_view_data_state(rows *builder, const calendar_event_set *core) {
    const calendar_view_state_word *state = calendar_view_state_of(core);
    rows_text_data(builder, CALENDAR_VIEW_KEY_STATE, core_str_from_cstr(state->word));
    rows_text_data(builder, CALENDAR_VIEW_KEY_STATE_WORDS, core_str_from_cstr(state->words));
}

void calendar_view_data_series(rows *builder, const venue_calendar_calendar *calendar, const uint8_t series[16]) {
    core_str_t name = venue_calendar_series_name(calendar, series);
    rows_text_data(builder, CALENDAR_VIEW_KEY_SERIES, name);
}

void calendar_view_data_link(rows *builder, uint8_t key, int64_t day) {
    char place[UPCOMING_LINK_BYTES];
    char date[WORDS_DATE_BYTES];
    core_buf_t link;
    CORE_BUF_START(&link, place);
    core_buf_put_str(&link, core_str_from_cstr("night:"));
    core_buf_put_str(&link, (core_str_t){date, words_date_text(day, date, sizeof date)});
    rows_text_data(builder, key, core_buf_str(&link));
}

static words_span calendar_view_span(const venue_calendar_entry *entry) {
    return (words_span){.start_utc = entry->core.start_utc, .end_utc = entry->core.end_utc};
}

static int64_t calendar_view_week_monday(int32_t shown) {
    int64_t day = shown < WORDS_FIRST_DAY ? WORDS_FIRST_DAY : shown;
    if (day > WORDS_LAST_DAY) day = WORDS_LAST_DAY;
    return day - (day + UPCOMING_THURSDAY_OFFSET) % UPCOMING_DAYS_IN_WEEK;
}

static uint8_t calendar_view_group_of(int32_t day, int32_t shown) {
    int64_t sunday = calendar_view_week_monday(shown) + UPCOMING_SUNDAY_INDEX;
    if (day <= sunday) return UPCOMING_GROUP_THIS_WEEK;
    return day <= sunday + UPCOMING_DAYS_IN_WEEK ? UPCOMING_GROUP_NEXT_WEEK : UPCOMING_GROUP_LATER;
}

static const char *calendar_view_group_words(uint8_t group) {
    if (group == UPCOMING_GROUP_THIS_WEEK) return "This week";
    return group == UPCOMING_GROUP_NEXT_WEEK ? "Next week" : "Later";
}

static void calendar_view_data_day_short(rows *builder, int64_t now_utc, words_span span) {
    char day_buf[WORDS_DAY_BYTES];
    int32_t shown = words_shown_day(now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    int32_t day = words_span_day(span, now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    const char *near = words_near_span(span, now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    if (day == shown && near != NULL) {
        rows_text_data(builder, CALENDAR_VIEW_KEY_DAY_SHORT, core_str_from_cstr(near));
        return;
    }
    int64_t monday = calendar_view_week_monday(shown);
    size_t length = words_day_text(day, day_buf, sizeof day_buf);
    bool in_fortnight = day >= monday && day <= monday + UPCOMING_SUNDAY_INDEX + UPCOMING_DAYS_IN_WEEK;
    if (in_fortnight && length > UPCOMING_MONTH_TAIL) length -= UPCOMING_MONTH_TAIL;
    rows_text_data(builder, CALENDAR_VIEW_KEY_DAY_SHORT, (core_str_t){day_buf, length});
}

static void calendar_view_data_start(rows *builder, const venue_calendar_entry *entry, int64_t now_utc, core_str_t start) {
    char place[UPCOMING_TEXT_BYTES];
    core_buf_t words;
    words_span span = calendar_view_span(entry);
    int32_t first = words_shown_day(span.start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    bool before = first < words_span_day(span, now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    const calendar_view_state_word *state = calendar_view_state_of(&entry->core);
    CORE_BUF_START(&words, place);
    core_buf_put_str(&words, core_str_from_cstr(before ? "since " : ""));
    core_buf_put_str(&words, start);
    rows_text_data(builder, CALENDAR_VIEW_KEY_START, core_buf_str(&words));
    rows_text_data(builder, CALENDAR_VIEW_KEY_END_WORDS,
                   state->words[0] != '\0' ? core_str_from_cstr(state->words) : core_buf_str(&words));
}

static void calendar_view_put_day_of_past(core_buf_t *words, int32_t day, int32_t shown) {
    char text[WORDS_DAY_BYTES];
    char date[WORDS_DATE_BYTES];
    char this_date[WORDS_DATE_BYTES];
    core_buf_put_str(words, (core_str_t){text, words_day_text(day, text, sizeof text)});
    if (words_date_text(day, date, sizeof date) != WORDS_DATE_BYTES) return;
    if (words_date_text(shown, this_date, sizeof this_date) != WORDS_DATE_BYTES) return;
    if (memcmp(date, this_date, UPCOMING_YEAR_BYTES) == 0) return;
    core_buf_put_char(words, ' ');
    core_buf_put_str(words, (core_str_t){date, UPCOMING_YEAR_BYTES});
}

static void calendar_view_data_past_short(rows *builder, int64_t now_utc, words_span span, core_str_t start) {
    char place[UPCOMING_TEXT_BYTES];
    core_buf_t words;
    CORE_BUF_START(&words, place);
    calendar_view_put_day_of_past(&words, words_shown_day(span.start_utc, VENUE_CALENDAR_UTC_OFFSET_S),
                                  words_shown_day(now_utc, VENUE_CALENDAR_UTC_OFFSET_S));
    rows_text_data(builder, CALENDAR_VIEW_KEY_DAY_SHORT, core_buf_str(&words));
    rows_text_data(builder, CALENDAR_VIEW_KEY_START, start);
    rows_text_data(builder, CALENDAR_VIEW_KEY_END_WORDS, start);
}

static void calendar_view_put_first_day(core_buf_t *words, const calendar_view_upcoming_read *read, words_span span) {
    char day[WORDS_DAY_BYTES];
    int32_t first = words_shown_day(span.start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    const char *near = words_near_span(span, read->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    if (read->days == CALENDAR_VIEW_PAST_DAYS) {
        calendar_view_put_day_of_past(words, first, words_shown_day(read->now_utc, VENUE_CALENDAR_UTC_OFFSET_S));
        return;
    }
    core_buf_put_str(words, near == NULL ? (core_str_t){day, words_day_text(first, day, sizeof day)} : core_str_from_cstr(near));
}

static void calendar_view_data_day(rows *builder, const calendar_view_upcoming_read *read, const venue_calendar_entry *entry) {
    char place[UPCOMING_TEXT_BYTES];
    char clock[WORDS_CLOCK_BYTES];
    core_buf_t words;
    words_span span = calendar_view_span(entry);
    CORE_BUF_START(&words, place);
    calendar_view_put_first_day(&words, read, span);
    core_buf_put_str(&words, core_str_from_cstr(", "));
    core_str_t start = {clock, words_clock_text(span.start_utc, VENUE_CALENDAR_UTC_OFFSET_S, clock, sizeof clock)};
    core_buf_put_str(&words, start);
    rows_text_data(builder, CALENDAR_VIEW_KEY_DAY_WORDS, core_buf_str(&words));
    if (read->days == CALENDAR_VIEW_PAST_DAYS) {
        calendar_view_data_past_short(builder, read->now_utc, span, start);
        return;
    }
    calendar_view_data_start(builder, entry, read->now_utc, start);
    calendar_view_data_day_short(builder, read->now_utc, span);
}

static void calendar_view_put_old_words(rows *builder, const venue_calendar_entry *entry) {
    int32_t night = words_shown_day(entry->core.start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_NIGHT, night < 0 ? 0u : (uint64_t)night);
    calendar_view_data_minutes(builder, CALENDAR_VIEW_KEY_END, entry->core.end_utc);
    calendar_view_data_state(builder, &entry->core);
    calendar_view_data_link(builder, CALENDAR_VIEW_KEY_TO, night);
}

static uint8_t calendar_view_group_shape(uint8_t group) {
    if (group == UPCOMING_GROUP_THIS_WEEK) return CALENDAR_VIEW_SHAPE_UPCOMING_THIS_WEEK;
    return group == UPCOMING_GROUP_NEXT_WEEK ? CALENDAR_VIEW_SHAPE_UPCOMING_NEXT_WEEK : CALENDAR_VIEW_SHAPE_UPCOMING_LATER;
}

static void calendar_view_put_begins(rows *builder, uint8_t group) {
    rows_begin(builder, calendar_view_group_shape(group));
    rows_text_data(builder, CALENDAR_VIEW_KEY_TEXT, core_str_from_cstr(calendar_view_group_words(group)));
}

static void calendar_view_put_upcoming_row(rows *builder, const calendar_view_upcoming_read *read,
                                           const venue_calendar_entry *entry, upcoming_last *last) {
    char uuid[WORDS_UUID_BYTES];
    calendar_view_title title = calendar_view_name(entry);
    words_span span = calendar_view_span(entry);
    int32_t shown = words_shown_day(read->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    uint8_t group = calendar_view_group_of(words_span_day(span, read->now_utc, VENUE_CALENDAR_UTC_OFFSET_S), shown);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_UPCOMING);
    size_t length = words_uuid_text(entry->core.event_id, uuid, sizeof uuid);
    rows_text_data(builder, CALENDAR_VIEW_KEY_EVENT, (core_str_t){uuid, length});
    rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE, (core_str_t){title.bytes, title.len});
    calendar_view_data_day(builder, read, entry);
    calendar_view_shorten(&title);
    rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE_SHORT, (core_str_t){title.bytes, title.len});
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, (core_str_t){uuid, length});
    calendar_view_put_old_words(builder, entry);
    uint8_t week = calendar_view_upcoming_facts(builder, read, entry, last->week);
    if (group != last->group && read->days != CALENDAR_VIEW_PAST_DAYS) calendar_view_put_begins(builder, group);
    *last = (upcoming_last){.group = group, .week = week};
}

static bool calendar_view_day_asked(const calendar_view_upcoming_read *read, const venue_calendar_entry *entry) {
    words_span span = calendar_view_span(entry);
    int32_t shown = words_shown_day(read->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    bool this_day = words_span_day(span, read->now_utc, VENUE_CALENDAR_UTC_OFFSET_S) == shown;
    if (read->days == CALENDAR_VIEW_EVERY_DAY) return true;
    if (span.end_utc <= read->now_utc) return false;
    if (read->days == CALENDAR_VIEW_FROM_THIS_DAY) return words_span_day(span, read->now_utc, VENUE_CALENDAR_UTC_OFFSET_S) >= shown;
    return this_day == (read->days == CALENDAR_VIEW_THIS_DAY);
}

static size_t calendar_view_asked_nights(const calendar_view_upcoming_read *read) {
    const venue_calendar_entry **events = read->scratch->events;
    venue_calendar_filter filter = {.now_utc = read->now_utc, .brand = read->brand};
    if (read->days == CALENDAR_VIEW_PAST_DAYS) return venue_calendar_past(read->calendar, &filter, events, CALENDAR_VIEW_EVENTS_CAP);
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
    upcoming_last last = {0};
    for (size_t index = first; index < first + shown; index++) {
        calendar_view_put_upcoming_row(builder, read, read->scratch->events[index], &last);
    }
    rows_rest(builder, CALENDAR_VIEW_SHAPE_UPCOMING, total - first - shown);
}

static bool calendar_view_read_whole(const calendar_view_upcoming_read *read) {
    return read != NULL && read->calendar != NULL && read->scratch != NULL && read->days <= CALENDAR_VIEW_PAST_DAYS;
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
