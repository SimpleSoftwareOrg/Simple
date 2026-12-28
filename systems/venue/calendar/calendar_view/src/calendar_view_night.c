#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/view/face/face_words.h"
#include "systems/venue/calendar/calendar_view/src/calendar_view_glue.h"

enum { NIGHT_COLUMNS = 30, NIGHT_LISTS = 4, NIGHT_WORDS_BYTES = 48, NIGHT_CALM_BYTES = 192 };
enum { NIGHT_STATUS_CANCELLED = 3 };

static const rows_field calendar_view_night_columns[NIGHT_COLUMNS] = {
    {.name = "id", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "night", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_NIGHT, .kind = ROWS_COLUMN_DAY,
     .label = "Night", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "day_words", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_DAY_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Day", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "count", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_COUNT, .kind = ROWS_COLUMN_NUMBER,
     .label = "Events", .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN},
    {.name = "earlier", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_EARLIER, .kind = ROWS_COLUMN_LINK,
     .label = "Night before", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "later", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_LATER, .kind = ROWS_COLUMN_LINK,
     .label = "Night after", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "earlier_words", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_EARLIER_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Night before", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "later_words", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_LATER_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Night after", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "found_earlier", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_FOUND_EARLIER, .kind = ROWS_COLUMN_LINK,
     .label = "Night before with an event", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "found_later", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_FOUND_LATER, .kind = ROWS_COLUMN_LINK,
     .label = "Night after with an event", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "text", .shape = CALENDAR_VIEW_SHAPE_NIGHT_CALM, .key = CALENDAR_VIEW_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "No event", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "id", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "title", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .label = "Event", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "time_words", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_SPAN, .kind = ROWS_COLUMN_WORDS,
     .label = "Time", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "start", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_START, .kind = ROWS_COLUMN_CLOCK,
     .label = "From", .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN},
    {.name = "end", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_END, .kind = ROWS_COLUMN_CLOCK,
     .label = "To", .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN},
    {.name = "kind", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_KIND, .kind = ROWS_COLUMN_WORDS,
     .label = "Kind", .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN},
    {.name = "series", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_SERIES, .kind = ROWS_COLUMN_WORDS,
     .label = "Series", .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN},
    {.name = "state", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_STATE, .kind = ROWS_COLUMN_STATE,
     .label = "State", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "state_words", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_STATE_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Status", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "over", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_OVER, .kind = ROWS_COLUMN_SWITCH,
     .label = "Over", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "line_up", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_LINE_UP, .kind = ROWS_COLUMN_WORDS,
     .label = "Line-up", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "beginning", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_BEGINNING, .kind = ROWS_COLUMN_WORDS,
     .label = "About", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "dress", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_DRESS, .kind = ROWS_COLUMN_WORDS,
     .label = "Dress code", .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN},
    {.name = "to", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_TO, .kind = ROWS_COLUMN_LINK,
     .label = "Open", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "id", .shape = CALENDAR_VIEW_SHAPE_NIGHT_TICKET, .key = CALENDAR_VIEW_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "name", .shape = CALENDAR_VIEW_SHAPE_NIGHT_TICKET, .key = CALENDAR_VIEW_KEY_NAME, .kind = ROWS_COLUMN_WORDS,
     .label = "Ticket", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "price", .shape = CALENDAR_VIEW_SHAPE_NIGHT_TICKET, .key = CALENDAR_VIEW_KEY_PRICE, .kind = ROWS_COLUMN_MONEY,
     .label = "Price", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "price_words", .shape = CALENDAR_VIEW_SHAPE_NIGHT_TICKET, .key = CALENDAR_VIEW_KEY_PRICE_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Price", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .words_of = CALENDAR_VIEW_KEY_PRICE},
    {.name = "text", .shape = CALENDAR_VIEW_SHAPE_NIGHT_NOTE, .key = CALENDAR_VIEW_KEY_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Note", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
};

static const rows_list calendar_view_night_lists[NIGHT_LISTS] = {
    {.name = "calm", .shape = CALENDAR_VIEW_SHAPE_NIGHT_CALM, .parent = CALENDAR_VIEW_SHAPE_NIGHT},
    {.name = "events", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .parent = CALENDAR_VIEW_SHAPE_NIGHT},
    {.name = "tickets", .shape = CALENDAR_VIEW_SHAPE_NIGHT_TICKET, .parent = CALENDAR_VIEW_SHAPE_NIGHT_EVENT},
    {.name = "notes", .shape = CALENDAR_VIEW_SHAPE_NIGHT_NOTE, .parent = CALENDAR_VIEW_SHAPE_NIGHT_EVENT},
};

const rows_table calendar_view_night_table = {.columns = calendar_view_night_columns,
                                              .lists = calendar_view_night_lists,
                                              .shape = CALENDAR_VIEW_SHAPE_NIGHT,
                                              .column_count = NIGHT_COLUMNS,
                                              .list_count = NIGHT_LISTS};

typedef struct calendar_view_night_around {
    const venue_calendar_entry *next;
    int32_t earlier;
    int32_t later;
    bool earlier_found;
    bool later_found;
    uint8_t reserved[6];
} calendar_view_night_around;

static int32_t calendar_view_night_of(const venue_calendar_entry *event) {
    return words_shown_day(event->core.start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
}

static void calendar_view_night_take_side(calendar_view_night_around *around, int32_t night, int32_t day) {
    int64_t away = (int64_t)day - night;
    if (away < 0 && -away <= CALENDAR_VIEW_NIGHTS_MAX && (!around->earlier_found || day > around->earlier)) {
        around->earlier = day;
        around->earlier_found = true;
    }
    if (away > 0 && away <= CALENDAR_VIEW_NIGHTS_MAX && (!around->later_found || day < around->later)) {
        around->later = day;
        around->later_found = true;
    }
}

static bool calendar_view_night_is_public(const venue_calendar_entry *event) {
    return event->core.status >= VENUE_CALENDAR_STATUS_PUBLISHED && event->core.status <= NIGHT_STATUS_CANCELLED;
}

static calendar_view_night_around calendar_view_night_look_around(const calendar_view_night_read *read, size_t total) {
    int32_t night = read->night;
    calendar_view_night_around around = {.earlier = night > WORDS_FIRST_DAY ? night - 1 : night,
                                         .later = night < WORDS_LAST_DAY ? night + 1 : night};
    for (size_t index = 0; index < total; index++) {
        const venue_calendar_entry *event = read->scratch->events[index];
        int32_t day = calendar_view_night_of(event);
        if (!calendar_view_night_is_public(event)) continue;
        calendar_view_night_take_side(&around, night, day);
        if (event->core.status == VENUE_CALENDAR_STATUS_PUBLISHED && day > night && around.next == NULL) around.next = event;
    }
    return around;
}

static size_t calendar_view_night_keep(const calendar_view_night_read *read, size_t total) {
    const venue_calendar_entry **events = read->scratch->events;
    size_t kept = 0;
    for (size_t index = 0; index < total; index++) {
        if (calendar_view_night_of(events[index]) != read->night) continue;
        events[kept] = events[index];
        kept++;
    }
    return kept;
}

static void calendar_view_night_put_day_words(core_buf_t *out, face_words *words, int32_t day) {
    const char *near = words_near_day(day, words->today);
    if (near != NULL) {
        core_buf_put_str(out, core_str_from_cstr(near));
        core_buf_put_str(out, core_str_from_cstr(", "));
    }
    core_buf_put_str(out, face_words_day(words, day));
}

static void calendar_view_night_day_words(rows *builder, uint8_t key, face_words *words, int32_t day) {
    char place[NIGHT_WORDS_BYTES];
    core_buf_t out;
    (void)core_buf_init(&out, place, sizeof place);
    calendar_view_night_put_day_words(&out, words, day);
    rows_text_data(builder, key, core_buf_str(&out));
}

static void calendar_view_night_put_side(rows *builder, face_words *words, int32_t day, uint8_t link_key) {
    uint8_t words_key = link_key == CALENDAR_VIEW_KEY_EARLIER ? CALENDAR_VIEW_KEY_EARLIER_WORDS
                                                              : CALENDAR_VIEW_KEY_LATER_WORDS;
    calendar_view_data_link(builder, link_key, day);
    rows_text_data(builder, words_key, face_words_day(words, day));
}

static void calendar_view_night_put_root(rows *builder, const calendar_view_night_read *read,
                                         const calendar_view_night_around *around, size_t count) {
    char date[WORDS_DATE_BYTES];
    face_words words = {.today = words_shown_day(read->now_utc, VENUE_CALENDAR_UTC_OFFSET_S),
                        .base_offset_s = VENUE_CALENDAR_UTC_OFFSET_S};
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT);
    size_t length = words_date_text(read->night, date, sizeof date);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, (core_str_t){date, length});
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_NIGHT, read->night < 0 ? 0u : (uint64_t)read->night);
    calendar_view_night_day_words(builder, CALENDAR_VIEW_KEY_DAY_WORDS, &words, read->night);
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_COUNT, count);
    calendar_view_night_put_side(builder, &words, around->earlier, CALENDAR_VIEW_KEY_EARLIER);
    calendar_view_night_put_side(builder, &words, around->later, CALENDAR_VIEW_KEY_LATER);
    if (around->earlier_found) calendar_view_data_link(builder, CALENDAR_VIEW_KEY_FOUND_EARLIER, around->earlier);
    if (around->later_found) calendar_view_data_link(builder, CALENDAR_VIEW_KEY_FOUND_LATER, around->later);
}

static calendar_view_title calendar_view_night_title(const venue_calendar_entry *event) {
    return calendar_view_name(event);
}

static void calendar_view_night_put_calm(rows *builder, const calendar_view_night_read *read,
                                         const venue_calendar_entry *next) {
    char place[NIGHT_CALM_BYTES];
    core_buf_t out;
    face_words words = {.today = words_shown_day(read->now_utc, VENUE_CALENDAR_UTC_OFFSET_S),
                        .base_offset_s = VENUE_CALENDAR_UTC_OFFSET_S};
    (void)core_buf_init(&out, place, sizeof place);
    core_buf_put_str(&out, core_str_from_cstr("No event on this night."));
    if (next != NULL) {
        calendar_view_title title = calendar_view_night_title(next);
        core_buf_put_str(&out, core_str_from_cstr(" Next: "));
        core_buf_put_str(&out, (core_str_t){title.bytes, title.len});
        core_buf_put_str(&out, core_str_from_cstr(", "));
        calendar_view_night_put_day_words(&out, &words, calendar_view_night_of(next));
        core_buf_put_char(&out, '.');
    }
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_CALM);
    rows_text_data(builder, CALENDAR_VIEW_KEY_TEXT, core_buf_str(&out));
}

static void calendar_view_night_put_times(rows *builder, const calendar_event_set *core) {
    char place[NIGHT_WORDS_BYTES];
    char clock[WORDS_CLOCK_BYTES];
    core_buf_t out;
    (void)core_buf_init(&out, place, sizeof place);
    size_t length = words_clock_text(core->start_utc, VENUE_CALENDAR_UTC_OFFSET_S, clock, sizeof clock);
    core_buf_put_str(&out, (core_str_t){clock, length});
    core_buf_put_str(&out, core_str_from_cstr(" to "));
    length = words_clock_text(core->end_utc, VENUE_CALENDAR_UTC_OFFSET_S, clock, sizeof clock);
    core_buf_put_str(&out, (core_str_t){clock, length});
    rows_text_data(builder, CALENDAR_VIEW_KEY_SPAN, core_buf_str(&out));
    calendar_view_data_minutes(builder, CALENDAR_VIEW_KEY_START, core->start_utc);
    calendar_view_data_minutes(builder, CALENDAR_VIEW_KEY_END, core->end_utc);
}

static void calendar_view_night_put_event_link(rows *builder, const venue_calendar_entry *event) {
    char place[NIGHT_WORDS_BYTES];
    char uuid[WORDS_UUID_BYTES];
    core_buf_t out;
    (void)core_buf_init(&out, place, sizeof place);
    core_buf_put_str(&out, core_str_from_cstr("event:"));
    core_buf_put_str(&out, (core_str_t){uuid, words_uuid_text(event->core.event_id, uuid, sizeof uuid)});
    rows_text_data(builder, CALENDAR_VIEW_KEY_TO, core_buf_str(&out));
}

static void calendar_view_night_put_event(rows *builder, const calendar_view_night_read *read,
                                          const venue_calendar_entry *event) {
    char uuid[WORDS_UUID_BYTES];
    calendar_view_title title = calendar_view_night_title(event);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_EVENT);
    size_t length = words_uuid_text(event->core.event_id, uuid, sizeof uuid);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, (core_str_t){uuid, length});
    rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE, (core_str_t){title.bytes, title.len});
    calendar_view_night_put_times(builder, &event->core);
    calendar_view_data_kind(builder, event->core.kind);
    calendar_view_data_series(builder, read->calendar, event->series);
    calendar_view_data_state(builder, &event->core);
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_OVER, event->core.end_utc <= read->now_utc ? 1u : 0u);
    calendar_view_night_texts(builder, read, event);
    calendar_view_night_put_event_link(builder, event);
    calendar_view_night_tickets(builder, read, event);
    calendar_view_night_notes(builder, read, event);
}

typedef struct calendar_view_night_events {
    size_t count;
    size_t shown;
} calendar_view_night_events;

static void calendar_view_night_put_events(rows *builder, const calendar_view_night_read *read,
                                           calendar_view_night_events *events, bool is_public) {
    for (size_t index = 0; index < events->count && events->shown < CALENDAR_VIEW_NIGHT_EVENTS; index++) {
        const venue_calendar_entry *event = read->scratch->events[index];
        if (calendar_view_night_is_public(event) != is_public) continue;
        calendar_view_night_put_event(builder, read, event);
        events->shown++;
    }
}

static void calendar_view_night_put_more(rows *builder, const calendar_view_night_read *read, size_t more) {
    char place[NIGHT_CALM_BYTES];
    char date[WORDS_DATE_BYTES];
    core_buf_t out;
    (void)core_buf_init(&out, place, sizeof place);
    core_buf_put_u64(&out, more);
    core_buf_put_str(&out, core_str_from_cstr(more == 1u ? " more event of this night is" : " more events of this night are"));
    core_buf_put_str(&out, core_str_from_cstr(" not shown here. To see all of them, ask Claude: \"Show me every event on "));
    core_buf_put_str(&out, (core_str_t){date, words_date_text(read->night, date, sizeof date)});
    core_buf_put_str(&out, core_str_from_cstr(".\""));
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_CALM);
    rows_text_data(builder, CALENDAR_VIEW_KEY_TEXT, core_buf_str(&out));
}

static bool calendar_view_night_read_sound(const calendar_view_night_read *read) {
    if (read == NULL || read->calendar == NULL || read->scratch == NULL) return false;
    return read->night >= WORDS_FIRST_DAY && read->night <= WORDS_LAST_DAY;
}

static size_t calendar_view_night_collect_all(const calendar_view_night_read *read) {
    venue_calendar_span everything = {.from_utc = INT64_MIN, .to_utc = INT64_MAX};
    return venue_calendar_events_between(read->calendar, &everything, read->scratch->events, CALENDAR_VIEW_EVENTS_CAP);
}

static void calendar_view_night_note_event(const venue_calendar_entry *event, bool is_public,
                                           const venue_calendar_entry **first_public,
                                           const venue_calendar_entry **first_other) {
    if (is_public) {
        if (*first_public == NULL) *first_public = event;
    } else if (*first_other == NULL) {
        *first_other = event;
    }
}

static void calendar_view_night_copy_around(const calendar_view_night_around *around,
                                            calendar_view_night_page *page) {
    page->earlier = around->earlier;
    page->later = around->later;
    page->earlier_found = around->earlier_found;
    page->later_found = around->later_found;
}

static void calendar_view_night_walk_page(const calendar_view_night_read *read, size_t total,
                                          calendar_view_night_page *page) {
    calendar_view_night_around around = {.earlier = read->night > WORDS_FIRST_DAY ? read->night - 1 : read->night,
                                         .later = read->night < WORDS_LAST_DAY ? read->night + 1 : read->night};
    const venue_calendar_entry *first_public = NULL;
    const venue_calendar_entry *first_other = NULL;
    for (size_t index = 0; index < total; index++) {
        const venue_calendar_entry *event = read->scratch->events[index];
        int32_t day = calendar_view_night_of(event);
        bool is_public = calendar_view_night_is_public(event);
        if (is_public) calendar_view_night_take_side(&around, read->night, day);
        if (day != read->night) continue;
        page->count++;
        calendar_view_night_note_event(event, is_public, &first_public, &first_other);
    }
    const venue_calendar_entry *first = first_public != NULL ? first_public : first_other;
    if (first != NULL) page->title = calendar_view_night_title(first);
    calendar_view_night_copy_around(&around, page);
}

bool calendar_view_night_around_page(const calendar_view_night_read *read, calendar_view_night_page *page) {
    if (page == NULL) return false;
    *page = (calendar_view_night_page){0};
    if (!calendar_view_night_read_sound(read)) return false;
    calendar_view_night_walk_page(read, calendar_view_night_collect_all(read), page);
    return true;
}

static void calendar_view_night_fill(rows *builder, const void *asked) {
    const calendar_view_night_read *read = asked;
    size_t total = calendar_view_night_collect_all(read);
    calendar_view_night_around around = calendar_view_night_look_around(read, total);
    calendar_view_night_events events = {.count = calendar_view_night_keep(read, total)};
    calendar_view_night_put_root(builder, read, &around, events.count);
    if (events.count == 0) calendar_view_night_put_calm(builder, read, around.next);
    if (events.count > CALENDAR_VIEW_NIGHT_EVENTS) {
        calendar_view_night_put_more(builder, read, events.count - CALENDAR_VIEW_NIGHT_EVENTS);
    }
    calendar_view_night_put_events(builder, read, &events, true);
    calendar_view_night_put_events(builder, read, &events, false);
    rows_rest(builder, CALENDAR_VIEW_SHAPE_NIGHT_EVENT, events.count - events.shown);
}

bool calendar_view_night_collect(const calendar_view_night_read *read, unsigned char *place, uint32_t capacity,
                                 uint32_t *bytes) {
    if (bytes != NULL) *bytes = 0;
    if (!calendar_view_night_read_sound(read)) return false;
    rows_reply reply = {.fill = calendar_view_night_fill, .subject = read};
    return rows_collect(&reply, place, capacity, bytes);
}
