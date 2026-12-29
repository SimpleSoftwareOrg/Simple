#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_shifts/src/view_shifts_glue.h"

enum { MINE_TEXT_BYTES = 128, MINE_DAY_BYTES = 48, MINE_COLUMNS = 14, MINE_LISTS = 1 };
enum { MINE_DAY_SECONDS = 86400, MINE_MINUTE_SECONDS = 60 };

static const rows_field view_shifts_mine_columns[MINE_COLUMNS] = {
    {.name = "event", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_EVENT, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "title", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .label = "Event", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "day_words", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_DAY_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Day", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "time_words", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_TIME_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Time", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "position", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_POSITION, .kind = ROWS_COLUMN_WORDS,
     .label = "Position", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "id", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "night", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_NIGHT, .kind = ROWS_COLUMN_DAY,
     .label = "Night", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "start", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_START, .kind = ROWS_COLUMN_CLOCK,
     .label = "From", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "end", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_END, .kind = ROWS_COLUMN_CLOCK,
     .label = "To", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "state", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_STATE, .kind = ROWS_COLUMN_STATE,
     .label = "State", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "overlap", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_OVERLAP, .kind = ROWS_COLUMN_SWITCH,
     .label = "Overlap", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "to", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_TO, .kind = ROWS_COLUMN_LINK,
     .label = "Open", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "work_words", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_WORK_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Your work", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "text", .shape = VIEW_SHIFTS_SHAPE_MINE_NOTE, .key = VIEW_SHIFTS_KEY_NOTE_TEXT, .kind = ROWS_COLUMN_WORDS,
     .label = "Note", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
};

static const rows_list view_shifts_mine_lists[MINE_LISTS] = {
    {.name = "notes", .shape = VIEW_SHIFTS_SHAPE_MINE_NOTE, .parent = VIEW_SHIFTS_SHAPE_MINE},
};

const rows_table view_shifts_mine_table = {.columns = view_shifts_mine_columns,
                                           .lists = view_shifts_mine_lists,
                                           .shape = VIEW_SHIFTS_SHAPE_MINE,
                                           .column_count = MINE_COLUMNS,
                                           .list_count = MINE_LISTS};

static void view_shifts_data(rows *builder, uint8_t key, const core_buf_t *text) {
    rows_text_data(builder, key, core_buf_str(text));
}

static core_str_t view_shifts_padded(const char *field, size_t capacity) {
    size_t length = 0;
    while (length < capacity && field[length] != 0) length++;
    return (core_str_t){field, length};
}

static void view_shifts_put_name(core_buf_t *out, const char *field, size_t capacity) {
    core_str_t name = view_shifts_padded(field, capacity);
    size_t kept = 0;
    bool cut = venue_calendar_name_cut(name, &kept);
    core_buf_put_str(out, (core_str_t){name.ptr, kept});
    if (cut) core_buf_put_str(out, core_str_from_cstr("\xE2\x80\xA6"));
}

static void view_shifts_data_title(rows *builder, const shifts_event *event) {
    char place[MINE_TEXT_BYTES];
    core_buf_t title;
    (void)core_buf_init(&title, place, sizeof place);
    if (event->calendar == NULL) {
        core_buf_put_str(&title, core_str_from_cstr("(removed from the calendar)"));
    } else {
        view_shifts_put_name(&title, event->calendar->name, sizeof event->calendar->name);
        if (core_buf_len(&title) == 0) core_buf_put_str(&title, core_str_from_cstr("(no name)"));
        if (event->calendar->core.status == VIEW_SHIFTS_CANCELLED) core_buf_put_str(&title, core_str_from_cstr(" (cancelled)"));
    }
    view_shifts_data(builder, VIEW_SHIFTS_KEY_TITLE, &title);
}

static bool view_shifts_runs_since_before(const view_shifts_subject *subject, const shifts_person_shift *item) {
    if (!subject->tells_running || item->shift.start_utc > subject->now_utc || item->shift.end_utc <= subject->now_utc) return false;
    return view_shifts_night_of(&item->event) < words_shown_day(subject->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
}

static void view_shifts_put_running(core_buf_t *words, const shifts_shift *shift) {
    char clock[WORDS_CLOCK_BYTES];
    size_t length = words_clock_text(shift->end_utc, VENUE_CALENDAR_UTC_OFFSET_S, clock, sizeof clock);
    core_buf_put_str(words, core_str_from_cstr("Still running, until "));
    core_buf_put_str(words, (core_str_t){clock, length});
}

static void view_shifts_put_day(core_buf_t *words, const view_shifts_subject *subject, const shifts_event *event) {
    char day[WORDS_DAY_BYTES];
    words_span span = {.start_utc = event->start_utc, .end_utc = event->end_utc};
    int32_t first = words_shown_day(span.start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    const char *near = words_near_span(span, subject->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    if (near != NULL) {
        core_buf_put_str(words, core_str_from_cstr(near));
        core_buf_put_str(words, core_str_from_cstr(", "));
    }
    core_buf_put_str(words, (core_str_t){day, words_day_text(first, day, sizeof day)});
}

static void view_shifts_data_day(rows *builder, const view_shifts_subject *subject, const shifts_person_shift *item) {
    char place[MINE_DAY_BYTES];
    core_buf_t words;
    (void)core_buf_init(&words, place, sizeof place);
    if (view_shifts_runs_since_before(subject, item)) view_shifts_put_running(&words, &item->shift);
    else view_shifts_put_day(&words, subject, &item->event);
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

static bool view_shifts_lost_night(const view_shifts_subject *subject, const shifts_event *event) {
    return subject->names_lost && event->state == SHIFTS_STATE_ORPHAN && event->start_utc > 0;
}

static void view_shifts_data_when(rows *builder, const view_shifts_subject *subject, const shifts_person_shift *item) {
    if (item->event.state == SHIFTS_STATE_ORPHAN) {
        if (view_shifts_lost_night(subject, &item->event)) view_shifts_data_day(builder, subject, item);
        else rows_text_data(builder, VIEW_SHIFTS_KEY_DAY_WORDS, core_str_from_cstr("(no date)"));
        rows_text_data(builder, VIEW_SHIFTS_KEY_TIME_WORDS, core_str_from_cstr("no times"));
        return;
    }
    view_shifts_data_day(builder, subject, item);
    view_shifts_data_time(builder, &item->shift);
}

static core_str_t view_shifts_position_words(const view_shifts_subject *subject, uint8_t position, core_buf_t *words) {
    const shifts_position *found = shifts_position_of(subject->roster, position);
    if (found != NULL) return view_shifts_padded(found->name, sizeof found->name);
    core_buf_put_str(words, core_str_from_cstr("position "));
    core_buf_put_u64(words, position);
    return core_buf_str(words);
}

static void view_shifts_data_position(rows *builder, const view_shifts_subject *subject, uint8_t position) {
    char place[MINE_TEXT_BYTES];
    core_buf_t words;
    (void)core_buf_init(&words, place, sizeof place);
    rows_text_data(builder, VIEW_SHIFTS_KEY_POSITION, view_shifts_position_words(subject, position, &words));
}

static void view_shifts_data_identity(rows *builder, const shifts_person_shift *item) {
    char place[MINE_TEXT_BYTES];
    char uuid[WORDS_UUID_BYTES];
    core_buf_t words;
    (void)core_buf_init(&words, place, sizeof place);
    core_buf_put_str(&words, (core_str_t){uuid, words_uuid_text(item->event.identity, uuid, sizeof uuid)});
    core_buf_put_char(&words, '.');
    core_buf_put_u64(&words, item->shift.position);
    core_buf_put_char(&words, '.');
    core_buf_put_u64(&words, item->shift.slot);
    view_shifts_data(builder, VIEW_SHIFTS_KEY_ROW, &words);
}

static void view_shifts_data_minutes(rows *builder, uint8_t key, int64_t utc) {
    int64_t local = utc % MINE_DAY_SECONDS + eutime_offset_s(utc, VENUE_CALENDAR_UTC_OFFSET_S);
    int64_t second = (local % MINE_DAY_SECONDS + MINE_DAY_SECONDS) % MINE_DAY_SECONDS;
    rows_unsigned_data(builder, key, (uint64_t)second / MINE_MINUTE_SECONDS);
}

static void view_shifts_data_clocks(rows *builder, const view_shifts_subject *subject, const shifts_person_shift *item) {
    int32_t night = view_shifts_night_of(&item->event);
    bool lost = item->event.state == SHIFTS_STATE_ORPHAN;
    if (lost && !view_shifts_lost_night(subject, &item->event)) return;
    rows_unsigned_data(builder, VIEW_SHIFTS_KEY_NIGHT, night < 0 ? 0u : (uint64_t)night);
    if (lost) return;
    view_shifts_data_minutes(builder, VIEW_SHIFTS_KEY_START, item->shift.start_utc);
    view_shifts_data_minutes(builder, VIEW_SHIFTS_KEY_END, item->shift.end_utc);
}

static const char *view_shifts_state_word(const shifts_event *event) {
    if (event->calendar == NULL) return "gone";
    return event->calendar->core.status == VIEW_SHIFTS_CANCELLED ? "cancelled" : "planned";
}

static void view_shifts_collect_others(const view_shifts_subject *subject, view_shifts_overlaps *overlaps, size_t shown) {
    shifts_query query = {.from_utc = INT64_MAX, .to_utc = INT64_MIN};
    overlaps->count = 0;
    for (size_t index = 0; index < shown; index++) {
        const shifts_person_shift *item = &subject->scratch->mine[index];
        if (item->event.state == SHIFTS_STATE_ORPHAN) continue;
        query.person = item->shift.person;
        if (item->shift.start_utc < query.from_utc) query.from_utc = item->shift.start_utc;
        if (item->shift.end_utc > query.to_utc) query.to_utc = item->shift.end_utc;
    }
    if (query.person == 0u) return;
    size_t found = view_shifts_walk(subject, &query, overlaps->others);
    overlaps->count = (found < VIEW_SHIFTS_MINE_CAP ? found : VIEW_SHIFTS_MINE_CAP) & UINT32_MAX;
}

static bool view_shifts_same_shift(const shifts_person_shift *left, const shifts_person_shift *right) {
    if (left->shift.position != right->shift.position || left->shift.slot != right->shift.slot) return false;
    return memcmp(left->event.identity, right->event.identity, STAFF_ID_BYTES) == 0;
}

static const shifts_person_shift *view_shifts_overlapping(const view_shifts_subject *subject, const view_shifts_overlaps *overlaps,
                                                          const shifts_person_shift *item) {
    if (item->event.state == SHIFTS_STATE_ORPHAN) return NULL;
    for (uint32_t index = 0; index < overlaps->count && index < VIEW_SHIFTS_MINE_CAP; index++) {
        const shifts_person_shift *other = &overlaps->others[index];
        if (other->shift.start_utc >= item->shift.end_utc) return NULL;
        subject->scratch->compared++;
        if (other->shift.end_utc > item->shift.start_utc && !view_shifts_same_shift(other, item)) return other;
    }
    return NULL;
}

static void view_shifts_data_link(rows *builder, const shifts_event *event) {
    char place[MINE_TEXT_BYTES];
    char date[WORDS_DATE_BYTES];
    core_buf_t words;
    if (event->calendar == NULL) return;
    int32_t night = view_shifts_night_of(event);
    (void)core_buf_init(&words, place, sizeof place);
    core_buf_put_str(&words, core_str_from_cstr("night:"));
    core_buf_put_str(&words, (core_str_t){date, words_date_text(night, date, sizeof date)});
    view_shifts_data(builder, VIEW_SHIFTS_KEY_TO, &words);
}

static void view_shifts_put_hours(core_buf_t *out, const shifts_shift *shift) {
    char clock[WORDS_CLOCK_BYTES];
    size_t length = words_clock_text(shift->start_utc, VENUE_CALENDAR_UTC_OFFSET_S, clock, sizeof clock);
    core_buf_put_str(out, core_str_from_cstr(", "));
    core_buf_put_str(out, (core_str_t){clock, length});
    core_buf_put_str(out, core_str_from_cstr(" to "));
    length = words_clock_text(shift->end_utc, VENUE_CALENDAR_UTC_OFFSET_S, clock, sizeof clock);
    core_buf_put_str(out, (core_str_t){clock, length});
}

static void view_shifts_data_work(rows *builder, const view_shifts_subject *subject, const shifts_person_shift *item) {
    char place[MINE_TEXT_BYTES];
    char numbered[MINE_TEXT_BYTES];
    core_buf_t words;
    core_buf_t position;
    (void)core_buf_init(&words, place, sizeof place);
    (void)core_buf_init(&position, numbered, sizeof numbered);
    core_buf_put_str(&words, core_str_from_cstr("You work: "));
    core_buf_put_str(&words, view_shifts_position_words(subject, item->shift.position, &position));
    if (item->event.state != SHIFTS_STATE_ORPHAN) view_shifts_put_hours(&words, &item->shift);
    view_shifts_data(builder, VIEW_SHIFTS_KEY_WORK_WORDS, &words);
}

static void view_shifts_data_note(rows *builder, const char *words) {
    rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE_NOTE);
    rows_text_data(builder, VIEW_SHIFTS_KEY_NOTE_TEXT, core_str_from_cstr(words));
}

static void view_shifts_put_other_name(core_buf_t *out, const shifts_person_shift *item, const shifts_person_shift *other) {
    if (memcmp(other->event.identity, item->event.identity, STAFF_ID_BYTES) == 0 || other->event.calendar == NULL) return;
    view_shifts_put_name(out, other->event.calendar->name, sizeof other->event.calendar->name);
}

__attribute__((noinline)) static void view_shifts_data_overlap(rows *builder, const shifts_person_shift *item, const shifts_person_shift *other) {
    char place[MINE_TEXT_BYTES];
    char clock[WORDS_CLOCK_BYTES];
    core_buf_t words;
    bool earlier = other->shift.start_utc <= item->shift.start_utc;
    int64_t moment = earlier ? other->shift.end_utc : other->shift.start_utc;
    (void)core_buf_init(&words, place, sizeof place);
    core_buf_put_str(&words, core_str_from_cstr("Overlaps "));
    size_t before = core_buf_len(&words);
    view_shifts_put_other_name(&words, item, other);
    if (core_buf_len(&words) == before) {
        view_shifts_data_note(builder, "This shift overlaps another one of yours.");
        return;
    }
    core_buf_put_str(&words, core_str_from_cstr(earlier ? ", until " : ", from "));
    core_buf_put_str(&words, (core_str_t){clock, words_clock_text(moment, VENUE_CALENDAR_UTC_OFFSET_S, clock, sizeof clock)});
    core_buf_put_char(&words, '.');
    rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE_NOTE);
    view_shifts_data(builder, VIEW_SHIFTS_KEY_NOTE_TEXT, &words);
}

static void view_shifts_data_notes(rows *builder, const char *state) {
    if (state[0] == 'c') view_shifts_data_note(builder, "This event is cancelled.");
    if (state[0] == 'g') view_shifts_data_note(builder, "This event is no longer in the calendar. Ask who plans the shifts.");
}

__attribute__((noinline)) static void view_shifts_put_mine_row(rows *builder, const view_shifts_subject *subject, const shifts_person_shift *item,
                                     const view_shifts_overlaps *overlaps) {
    char uuid[WORDS_UUID_BYTES];
    const char *state = view_shifts_state_word(&item->event);
    const shifts_person_shift *other = overlaps == NULL ? NULL : view_shifts_overlapping(subject, overlaps, item);
    rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE);
    size_t length = words_uuid_text(item->event.identity, uuid, sizeof uuid);
    rows_text_data(builder, VIEW_SHIFTS_KEY_EVENT, (core_str_t){uuid, length});
    view_shifts_data_title(builder, &item->event);
    view_shifts_data_when(builder, subject, item);
    view_shifts_data_position(builder, subject, item->shift.position);
    view_shifts_data_identity(builder, item);
    view_shifts_data_clocks(builder, subject, item);
    rows_text_data(builder, VIEW_SHIFTS_KEY_STATE, core_str_from_cstr(state));
    if (overlaps != NULL) rows_unsigned_data(builder, VIEW_SHIFTS_KEY_OVERLAP, other != NULL ? 1u : 0u);
    view_shifts_data_link(builder, &item->event);
    view_shifts_data_work(builder, subject, item);
    view_shifts_data_notes(builder, state);
    if (other != NULL) view_shifts_data_overlap(builder, item, other);
}

typedef struct view_shifts_mine_asked {
    const view_shifts_subject *subject;
    view_shifts_nights nights;
    uint32_t rows;
    uint8_t reserved[4];
    view_shifts_overlaps *overlaps;
} view_shifts_mine_asked;

static void view_shifts_fill_mine_rows(rows *builder, const void *asked_rows) {
    const view_shifts_mine_asked *asked = asked_rows;
    view_shifts_scratch *scratch = asked->subject->scratch;
    scratch->walks = 0;
    scratch->compared = 0;
    bool upcoming = asked->nights.from_night == 0 && asked->nights.to_night == 0;
    size_t found = upcoming ? view_shifts_collect_upcoming(asked->subject, asked->nights.person)
                            : view_shifts_collect_days(asked->subject, &asked->nights);
    size_t total = found + scratch->second;
    size_t kept = total < VIEW_SHIFTS_MINE_CAP ? total : VIEW_SHIFTS_MINE_CAP;
    size_t shown = kept < asked->rows ? kept : asked->rows;
    if (asked->overlaps != NULL) view_shifts_collect_others(asked->subject, asked->overlaps, shown);
    for (size_t index = 0; index < shown; index++) {
        view_shifts_put_mine_row(builder, asked->subject, &scratch->mine[index], asked->overlaps);
    }
    rows_rest(builder, VIEW_SHIFTS_SHAPE_MINE, total - shown);
}

static void view_shifts_name_lost(view_shifts_subject *subject, const view_shifts_mine_read *read) {
    int32_t shown = words_shown_day(read->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    bool upcoming = read->from_night == 0 && read->to_night == 0;
    bool from_tonight = upcoming || read->earlier != VIEW_SHIFTS_EARLIER_NONE || read->from_night < shown;
    subject->names_lost = read->names_lost;
    subject->lost_from = from_tonight ? shown : read->from_night;
    subject->lost_to = upcoming ? INT32_MAX : read->to_night;
}

static bool view_shifts_nights_sound(int32_t from_night, int32_t to_night) {
    if (from_night < 0 || from_night > to_night || to_night > VIEW_SHIFTS_NIGHT_MAX) return false;
    return to_night - from_night < VIEW_SHIFTS_MINE_NIGHTS;
}

static bool view_shifts_read_whole(const view_shifts_mine_read *read) {
    if (read == NULL || read->person == 0u || read->rows == 0u || read->earlier > VIEW_SHIFTS_EARLIER_UNTOLD) return false;
    if (!view_shifts_nights_sound(read->from_night, read->to_night)) return false;
    return read->roster != NULL && read->calendar != NULL && read->people != NULL && read->scratch != NULL;
}

bool view_shifts_mine_collect(const view_shifts_mine_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    if (bytes != NULL) *bytes = 0;
    if (!view_shifts_read_whole(read)) return false;
    view_shifts_subject subject = {.roster = read->roster, .calendar = read->calendar, .people = read->people,
                                   .scratch = read->scratch, .now_utc = read->now_utc,
                                   .tells_running = read->earlier != VIEW_SHIFTS_EARLIER_NONE};
    view_shifts_name_lost(&subject, read);
    view_shifts_mine_asked asked = {.subject = &subject, .rows = read->rows, .overlaps = read->overlaps,
                                    .nights = {.person = read->person, .from_night = read->from_night, .to_night = read->to_night,
                                               .earlier = read->earlier}};
    rows_reply reply = {.fill = view_shifts_fill_mine_rows, .subject = &asked};
    return rows_collect(&reply, place, capacity, bytes);
}
