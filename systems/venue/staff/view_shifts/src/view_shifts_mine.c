#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "systems/venue/staff/view_shifts/src/view_shifts_glue.h"

enum { MINE_TEXT_BYTES = 128, MINE_COLUMNS = 5 };

static const rows_field view_shifts_mine_columns[MINE_COLUMNS] = {
    {.name = "event", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_EVENT, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "title", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_TITLE, .kind = ROWS_COLUMN_WORDS},
    {.name = "day_words", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_DAY_WORDS, .kind = ROWS_COLUMN_WORDS},
    {.name = "time_words", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_TIME_WORDS, .kind = ROWS_COLUMN_WORDS},
    {.name = "position", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_POSITION, .kind = ROWS_COLUMN_WORDS},
};

const rows_table view_shifts_mine_table = {.columns = view_shifts_mine_columns,
                                           .shape = VIEW_SHIFTS_SHAPE_MINE,
                                           .column_count = MINE_COLUMNS};

static void view_shifts_data(rows *builder, uint8_t key, const core_buf_t *text) {
    rows_text_data(builder, key, core_buf_str(text));
}

static core_str_t view_shifts_padded(const char *field, size_t capacity) {
    size_t length = 0;
    while (length < capacity && field[length] != 0) length++;
    return (core_str_t){field, length};
}

static void view_shifts_data_title(rows *builder, const shifts_event *event) {
    char place[MINE_TEXT_BYTES];
    core_buf_t title;
    (void)core_buf_init(&title, place, sizeof place);
    if (event->calendar == NULL) {
        core_buf_put_str(&title, core_str_from_cstr("(removed from the calendar)"));
    } else {
        core_str_t name = view_shifts_padded(event->calendar->name, sizeof event->calendar->name);
        core_buf_put_str(&title, name.len == 0 ? core_str_from_cstr("(no name)") : name);
        if (event->calendar->core.status == VIEW_SHIFTS_CANCELLED) core_buf_put_str(&title, core_str_from_cstr(" (cancelled)"));
    }
    view_shifts_data(builder, VIEW_SHIFTS_KEY_TITLE, &title);
}

static void view_shifts_data_day(rows *builder, const view_shifts_subject *subject, const shifts_event *event) {
    char place[MINE_TEXT_BYTES];
    char day[WORDS_DAY_BYTES];
    core_buf_t words;
    words_span span = {.start_utc = event->start_utc, .end_utc = event->end_utc};
    int32_t first = words_shown_day(span.start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    const char *near = words_near_span(span, subject->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    (void)core_buf_init(&words, place, sizeof place);
    if (near != NULL) {
        core_buf_put_str(&words, core_str_from_cstr(near));
        core_buf_put_str(&words, core_str_from_cstr(", "));
    }
    core_buf_put_str(&words, (core_str_t){day, words_day_text(first, day, sizeof day)});
    view_shifts_data(builder, VIEW_SHIFTS_KEY_DAY_WORDS, &words);
}

static void view_shifts_data_time(rows *builder, const shifts_shift *shift) {
    char place[MINE_TEXT_BYTES];
    char clock[WORDS_CLOCK_BYTES];
    core_buf_t words;
    (void)core_buf_init(&words, place, sizeof place);
    core_buf_put_str(&words, (core_str_t){clock, words_clock_text(shift->start_utc, VENUE_CALENDAR_UTC_OFFSET_S, clock, sizeof clock)});
    core_buf_put_str(&words, core_str_from_cstr(" to "));
    core_buf_put_str(&words, (core_str_t){clock, words_clock_text(shift->end_utc, VENUE_CALENDAR_UTC_OFFSET_S, clock, sizeof clock)});
    view_shifts_data(builder, VIEW_SHIFTS_KEY_TIME_WORDS, &words);
}

static void view_shifts_data_when(rows *builder, const view_shifts_subject *subject, const shifts_person_shift *item) {
    if (item->event.state == SHIFTS_STATE_ORPHAN) {
        rows_text_data(builder, VIEW_SHIFTS_KEY_DAY_WORDS, core_str_from_cstr("(no date)"));
        rows_text_data(builder, VIEW_SHIFTS_KEY_TIME_WORDS, core_str_from_cstr("no times"));
        return;
    }
    view_shifts_data_day(builder, subject, &item->event);
    view_shifts_data_time(builder, &item->shift);
}

static void view_shifts_data_position(rows *builder, const view_shifts_subject *subject, uint8_t position) {
    char place[MINE_TEXT_BYTES];
    core_buf_t words;
    const shifts_position *found = shifts_position_of(subject->roster, position);
    (void)core_buf_init(&words, place, sizeof place);
    if (found == NULL) {
        core_buf_put_str(&words, core_str_from_cstr("position "));
        core_buf_put_u64(&words, position);
    } else {
        core_buf_put_str(&words, view_shifts_padded(found->name, sizeof found->name));
    }
    view_shifts_data(builder, VIEW_SHIFTS_KEY_POSITION, &words);
}

static void view_shifts_put_mine_row(rows *builder, const view_shifts_subject *subject, const shifts_person_shift *item) {
    char uuid[WORDS_UUID_BYTES];
    rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE);
    size_t length = words_uuid_text(item->event.identity, uuid, sizeof uuid);
    rows_text_data(builder, VIEW_SHIFTS_KEY_EVENT, (core_str_t){uuid, length});
    view_shifts_data_title(builder, &item->event);
    view_shifts_data_when(builder, subject, item);
    view_shifts_data_position(builder, subject, item->shift.position);
}

typedef struct view_shifts_mine_asked {
    const view_shifts_subject *subject;
    uint32_t person;
    uint32_t rows;
} view_shifts_mine_asked;

static void view_shifts_fill_mine_rows(rows *builder, const void *asked_rows) {
    const view_shifts_mine_asked *asked = asked_rows;
    view_shifts_scratch *scratch = asked->subject->scratch;
    (void)view_shifts_collect_upcoming(asked->subject, asked->person);
    size_t total = (size_t)scratch->first + scratch->second;
    if (total > VIEW_SHIFTS_MINE_CAP) total = VIEW_SHIFTS_MINE_CAP;
    size_t shown = total < asked->rows ? total : asked->rows;
    for (size_t index = 0; index < shown; index++) view_shifts_put_mine_row(builder, asked->subject, &scratch->mine[index]);
    rows_rest(builder, VIEW_SHIFTS_SHAPE_MINE, total - shown);
}

static bool view_shifts_read_whole(const view_shifts_mine_read *read) {
    if (read == NULL || read->person == 0u || read->rows == 0u) return false;
    return read->roster != NULL && read->calendar != NULL && read->people != NULL && read->scratch != NULL;
}

bool view_shifts_mine_collect(const view_shifts_mine_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    if (bytes != NULL) *bytes = 0;
    if (!view_shifts_read_whole(read)) return false;
    view_shifts_subject subject = {.roster = read->roster, .calendar = read->calendar, .people = read->people,
                                   .scratch = read->scratch, .now_utc = read->now_utc};
    view_shifts_mine_asked asked = {.subject = &subject, .person = read->person, .rows = read->rows};
    rows_reply reply = {.fill = view_shifts_fill_mine_rows, .subject = &asked};
    return rows_collect(&reply, place, capacity, bytes);
}
