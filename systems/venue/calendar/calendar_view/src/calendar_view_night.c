#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/calendar/calendar_view/src/calendar_view_glue.h"

enum { NIGHT_COLUMNS = 32, NIGHT_LISTS = 2 };
enum { NIGHT_STATUS_CANCELLED = 3 };

static const rows_field calendar_view_night_columns[NIGHT_COLUMNS] = {
    {.name = "id", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "The night, YYYY-MM-DD"},
    {.name = "night_day", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_NIGHT_DAY, .kind = ROWS_COLUMN_DAY,
     .label = "Night", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "The day on which its events begin; a day lasts from 07:00 to 07:00"},
    {.name = "events_count", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_COUNT, .kind = ROWS_COLUMN_NUMBER,
     .label = "Events", .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN,
     .fact = "How many events the night has, drafts and cancelled ones included"},
    {.name = "left_out_count", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_LEFT_OUT, .kind = ROWS_COLUMN_NUMBER,
     .label = "Not in the list", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "How many of them are not in the list events, which holds at most 8"},
    {.name = "next_title", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_NEXT_TITLE, .kind = ROWS_COLUMN_WORDS,
     .label = "Next event", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "The first published event of a later night; not known: there is none"},
    {.name = "next_day", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_NEXT_DAY, .kind = ROWS_COLUMN_DAY,
     .label = "Next night", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "The night of that event"},
    {.name = "next_start_at", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_NEXT_START_AT, .kind = ROWS_COLUMN_MOMENT,
     .label = "Next begins", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "When that event begins"},
    {.name = "next_end_at", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_NEXT_END_AT, .kind = ROWS_COLUMN_MOMENT,
     .label = "Next ends", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "When that event ends"},
    {.name = "next_in_days_count", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_NEXT_IN_DAYS, .kind = ROWS_COLUMN_NUMBER,
     .label = "Days to the next", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "Days from today to the night of that event, below zero when it has passed"},
    {.name = "to_next", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_TO_NEXT, .kind = ROWS_COLUMN_LINK,
     .label = "Open the next", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .thing = "night",
     .fact = "The page of that night"},
    {.name = "earlier_day", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_EARLIER, .kind = ROWS_COLUMN_DAY,
     .label = "Night before", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "The nearest earlier night with an event, at most 62 nights away; not known: none"},
    {.name = "later_day", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_LATER, .kind = ROWS_COLUMN_DAY,
     .label = "Night after", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "The nearest later night with an event, at most 62 nights away; not known: none"},
    {.name = "to_earlier", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_TO_EARLIER, .kind = ROWS_COLUMN_LINK,
     .label = "Open the night before", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .thing = "night",
     .fact = "The page of the earlier night"},
    {.name = "to_later", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_TO_LATER, .kind = ROWS_COLUMN_LINK,
     .label = "Open the night after", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .thing = "night",
     .fact = "The page of the later night"},
    {.name = "id", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "The event"},
    {.name = "title", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .label = "Event", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "Its name"},
    {.name = "start_at", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_START_AT, .kind = ROWS_COLUMN_MOMENT,
     .label = "Begins", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "When it begins"},
    {.name = "end_at", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_END_AT, .kind = ROWS_COLUMN_MOMENT,
     .label = "Ends", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "When it ends"},
    {.name = "kind", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_KIND, .kind = ROWS_COLUMN_STATE,
     .label = "Kind", .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN, .states = "party social class",
     .fact = "What it is; not known: nobody entered it"},
    {.name = "series", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_SERIES, .kind = ROWS_COLUMN_WORDS,
     .label = "Series", .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN,
     .fact = "The name of its series; not known: it belongs to none"},
    {.name = "state", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_STATE, .kind = ROWS_COLUMN_STATE,
     .label = "State", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .states = "draft open completed cancelled hidden sold_out",
     .fact = "Open is published and has tickets, hidden is not public"},
    {.name = "over", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_OVER, .kind = ROWS_COLUMN_SWITCH,
     .label = "Over", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "Its end has passed, whatever its state"},
    {.name = "line_up", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_LINE_UP, .kind = ROWS_COLUMN_WORDS,
     .label = "Line-up", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "The names in it with commas, at most 240 bytes; not known: not in the calendar yet"},
    {.name = "line_up_more_count", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_LINE_UP_MORE, .kind = ROWS_COLUMN_NUMBER,
     .label = "More in the line-up", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "How many names did not fit into line_up"},
    {.name = "about", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_BEGINNING, .kind = ROWS_COLUMN_WORDS,
     .label = "About", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "The short text of the website, cut at 280 bytes; not known: there is none"},
    {.name = "dress", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_DRESS, .kind = ROWS_COLUMN_WORDS,
     .label = "Dress code", .rank = ROWS_RANK_WIDE, .class = ROWS_CLASS_OPEN,
     .fact = "The dress code, cut at 160 bytes; not known: nobody said one"},
    {.name = "texts", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .key = CALENDAR_VIEW_KEY_TEXTS, .kind = ROWS_COLUMN_STATE,
     .label = "Texts", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN, .states = "whole cut missing",
     .fact = "The texts of the website here: whole, cut because too long, or not arrived"},
    {.name = "id", .shape = CALENDAR_VIEW_SHAPE_NIGHT_TICKET, .key = CALENDAR_VIEW_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "The ticket: its event and place"},
    {.name = "name", .shape = CALENDAR_VIEW_SHAPE_NIGHT_TICKET, .key = CALENDAR_VIEW_KEY_NAME, .kind = ROWS_COLUMN_WORDS,
     .label = "Ticket", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "Its name; not known: it has none"},
    {.name = "number_count", .shape = CALENDAR_VIEW_SHAPE_NIGHT_TICKET, .key = CALENDAR_VIEW_KEY_NUMBER, .kind = ROWS_COLUMN_NUMBER,
     .label = "Place", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "Its place among the tickets of the event, from 1"},
    {.name = "price_cents", .shape = CALENDAR_VIEW_SHAPE_NIGHT_TICKET, .key = CALENDAR_VIEW_KEY_PRICE, .kind = ROWS_COLUMN_MONEY,
     .label = "Price", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "What it costs at the door; 0 is free"},
    {.name = "for_two", .shape = CALENDAR_VIEW_SHAPE_NIGHT_TICKET, .key = CALENDAR_VIEW_KEY_FOR_TWO, .kind = ROWS_COLUMN_SWITCH,
     .label = "For two", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "One ticket lets two people in"},
};

static const rows_list calendar_view_night_lists[NIGHT_LISTS] = {
    {.name = "events", .shape = CALENDAR_VIEW_SHAPE_NIGHT_EVENT, .parent = CALENDAR_VIEW_SHAPE_NIGHT},
    {.name = "tickets", .shape = CALENDAR_VIEW_SHAPE_NIGHT_TICKET, .parent = CALENDAR_VIEW_SHAPE_NIGHT_EVENT},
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
    calendar_view_night_around around = {0};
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

static void calendar_view_night_put_next(rows *builder, const calendar_view_night_read *read, const venue_calendar_entry *next) {
    int32_t day = calendar_view_night_of(next);
    calendar_view_title title = calendar_view_name(next);
    rows_text_data(builder, CALENDAR_VIEW_KEY_NEXT_TITLE, (core_str_t){title.bytes, title.len});
    calendar_view_fact_day(builder, CALENDAR_VIEW_KEY_NEXT_DAY, day);
    calendar_view_fact_moment(builder, CALENDAR_VIEW_KEY_NEXT_START_AT, next->core.start_utc);
    calendar_view_fact_moment(builder, CALENDAR_VIEW_KEY_NEXT_END_AT, next->core.end_utc);
    rows_signed_data(builder, CALENDAR_VIEW_KEY_NEXT_IN_DAYS, (int64_t)day - words_shown_day(read->now_utc, VENUE_CALENDAR_UTC_OFFSET_S));
    calendar_view_data_link(builder, CALENDAR_VIEW_KEY_TO_NEXT, day);
}

static void calendar_view_night_put_sides(rows *builder, const calendar_view_night_around *around) {
    if (around->earlier_found) {
        calendar_view_fact_day(builder, CALENDAR_VIEW_KEY_EARLIER, around->earlier);
        calendar_view_data_link(builder, CALENDAR_VIEW_KEY_TO_EARLIER, around->earlier);
    }
    if (around->later_found) {
        calendar_view_fact_day(builder, CALENDAR_VIEW_KEY_LATER, around->later);
        calendar_view_data_link(builder, CALENDAR_VIEW_KEY_TO_LATER, around->later);
    }
}

static void calendar_view_night_put_root(rows *builder, const calendar_view_night_read *read,
                                         const calendar_view_night_around *around, size_t count) {
    char date[WORDS_DATE_BYTES];
    size_t left_out = count > CALENDAR_VIEW_NIGHT_EVENTS ? count - CALENDAR_VIEW_NIGHT_EVENTS : 0;
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT);
    size_t length = words_date_text(read->night, date, sizeof date);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, (core_str_t){date, length});
    calendar_view_fact_day(builder, CALENDAR_VIEW_KEY_NIGHT_DAY, read->night);
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_COUNT, count);
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_LEFT_OUT, left_out);
    if (around->next != NULL) calendar_view_night_put_next(builder, read, around->next);
    calendar_view_night_put_sides(builder, around);
}

static void calendar_view_night_put_event(rows *builder, const calendar_view_night_read *read,
                                          const venue_calendar_entry *event) {
    char uuid[WORDS_UUID_BYTES];
    calendar_view_title title = calendar_view_name(event);
    core_str_t series = venue_calendar_series_name(read->calendar, event->series);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_EVENT);
    size_t length = words_uuid_text(event->core.event_id, uuid, sizeof uuid);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, (core_str_t){uuid, length});
    rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE, (core_str_t){title.bytes, title.len});
    calendar_view_fact_moment(builder, CALENDAR_VIEW_KEY_START_AT, event->core.start_utc);
    calendar_view_fact_moment(builder, CALENDAR_VIEW_KEY_END_AT, event->core.end_utc);
    calendar_view_fact_kind(builder, event->core.kind);
    if (series.len > 0) rows_text_data(builder, CALENDAR_VIEW_KEY_SERIES, series);
    calendar_view_fact_state(builder, &event->core);
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_OVER, event->core.end_utc <= read->now_utc ? 1u : 0u);
    calendar_view_night_texts(builder, read, event);
    calendar_view_night_tickets(builder, read, event);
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
    if (first != NULL) page->title = calendar_view_name(first);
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
