#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/narrow.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_shifts/src/view_shifts_glue.h"

enum { MINE_TEXT_BYTES = 128, MINE_DAY_BYTES = 48, MINE_COLUMNS = 27, MINE_LISTS = 1 };
enum { MINE_DAY_SECONDS = 86400, MINE_MINUTE_SECONDS = 60 };

static const rows_field view_shifts_mine_columns[MINE_COLUMNS] = {
    {.name = "event", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_EVENT, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "The event of the shift"},
    {.name = "title", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_TITLE, .kind = ROWS_COLUMN_WORDS,
     .label = "Event", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "day_words", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_DAY_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Day", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "time_words", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_TIME_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Time", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "position", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_POSITION, .kind = ROWS_COLUMN_WORDS,
     .label = "Position", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "id", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY,
     .label = "Number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "The shift: its event, position and place"},
    {.name = "night", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_NIGHT, .kind = ROWS_COLUMN_DAY,
     .label = "Night", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "start", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_START, .kind = ROWS_COLUMN_CLOCK,
     .label = "From", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "end", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_END, .kind = ROWS_COLUMN_CLOCK,
     .label = "To", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN},
    {.name = "state", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_STATE, .kind = ROWS_COLUMN_STATE,
     .label = "State", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "How the event stands; gone: it is no longer in the calendar", .states = "planned cancelled gone"},
    {.name = "overlap", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_OVERLAP, .kind = ROWS_COLUMN_SWITCH,
     .label = "Overlap", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "This shift overlaps another one of the same person; not known: nobody asked"},
    {.name = "to", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_TO, .kind = ROWS_COLUMN_LINK,
     .label = "Open", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night"},
    {.name = "work_words", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_WORK_WORDS, .kind = ROWS_COLUMN_WORDS,
     .label = "Your work", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN},
    {.name = "event_title", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_EVENT_TITLE, .kind = ROWS_COLUMN_WORDS,
     .label = "Event", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "The name of the event; not known: the event is gone or has no name"},
    {.name = "position_name", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_POSITION_NAME, .kind = ROWS_COLUMN_WORDS,
     .label = "Position", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "The name of the position; not known: it has none any more"},
    {.name = "position_number", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_POSITION_NUMBER, .kind = ROWS_COLUMN_NUMBER,
     .label = "Position number", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "The number of the position"},
    {.name = "night_day", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_NIGHT_DAY, .kind = ROWS_COLUMN_DAY,
     .label = "Night", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "The day on which the event begins, from 07:00 to 07:00; not known: the event is gone without a date"},
    {.name = "start_at", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_START_AT, .kind = ROWS_COLUMN_MOMENT,
     .label = "From", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "When the shift begins; not known: the event was taken out before it began"},
    {.name = "end_at", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_END_AT, .kind = ROWS_COLUMN_MOMENT,
     .label = "To", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN,
     .fact = "When the shift ends; not known: the event was taken out before it began"},
    {.name = "near", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_NEAR, .kind = ROWS_COLUMN_STATE,
     .label = "Near", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "The day of the event seen from now; today: it begins before 18:00; other: any other day", .states = "tonight today tomorrow other"},
    {.name = "from_before", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_FROM_BEFORE, .kind = ROWS_COLUMN_SWITCH,
     .label = "Still running", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "The shift runs now and its event began on an earlier day than this one"},
    {.name = "overlap_title", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_OVERLAP_TITLE, .kind = ROWS_COLUMN_WORDS,
     .label = "Overlaps", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "The event of the overlapping shift; not known: the same event, a gone one or no overlap"},
    {.name = "overlap_start_at", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_OVERLAP_START_AT, .kind = ROWS_COLUMN_MOMENT,
     .label = "Other from", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "When the overlapping shift begins; not known: no overlap"},
    {.name = "overlap_end_at", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_OVERLAP_END_AT, .kind = ROWS_COLUMN_MOMENT,
     .label = "Other to", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "When the overlapping shift ends; not known: no overlap"},
    {.name = "leads", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_LEADS, .kind = ROWS_COLUMN_SWITCH,
     .label = "First", .rank = ROWS_RANK_THING, .class = ROWS_CLASS_OPEN,
     .fact = "The first of these shifts whose event stands and is not cancelled"},
    {.name = "to_night", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_TO_NIGHT, .kind = ROWS_COLUMN_LINK,
     .label = "Open", .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .thing = "night",
     .fact = "The page of the night; not known: the event is gone"},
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

core_str_t view_shifts_padded(const char *field, size_t capacity) {
    size_t length = 0;
    while (length < capacity && field[length] != 0) length++;
    return (core_str_t){field, length};
}

void view_shifts_put_name(core_buf_t *out, const char *field, size_t capacity) {
    core_str_t name = view_shifts_padded(field, capacity);
    size_t kept = 0;
    bool cut = venue_calendar_name_cut(name, &kept);
    core_buf_put_str(out, (core_str_t){name.ptr, kept});
    if (cut) core_buf_put_str(out, core_str_from_cstr("\xE2\x80\xA6"));
}

static void view_shifts_data_title(rows *builder, const shifts_event *event) {
    char place[MINE_TEXT_BYTES];
    core_buf_t title;
    CORE_BUF_START(&title, place);
    if (event->calendar == NULL) {
        core_buf_put_str(&title, core_str_from_cstr("(removed from the calendar)"));
    } else {
        view_shifts_put_name(&title, event->calendar->name, sizeof event->calendar->name);
        if (core_buf_len(&title) == 0) core_buf_put_str(&title, core_str_from_cstr("(no name)"));
        if (event->calendar->core.status == VIEW_SHIFTS_CANCELLED) core_buf_put_str(&title, core_str_from_cstr(" (cancelled)"));
    }
    view_shifts_data(builder, VIEW_SHIFTS_KEY_TITLE, &title);
}

bool view_shifts_runs_since_before(const view_shifts_subject *subject, const shifts_person_shift *item) {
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
    CORE_BUF_START(&words, place);
    if (view_shifts_runs_since_before(subject, item)) view_shifts_put_running(&words, &item->shift);
    else view_shifts_put_day(&words, subject, &item->event);
    view_shifts_data(builder, VIEW_SHIFTS_KEY_DAY_WORDS, &words);
}

static void view_shifts_data_time(rows *builder, const shifts_shift *shift) {
    char place[MINE_TEXT_BYTES];
    char clock[WORDS_CLOCK_BYTES];
    core_buf_t words;
    CORE_BUF_START(&words, place);
    core_buf_put_str(&words, (core_str_t){clock, words_clock_text(shift->start_utc, VENUE_CALENDAR_UTC_OFFSET_S, clock, sizeof clock)});
    core_buf_put_str(&words, core_str_from_cstr(" to "));
    core_buf_put_str(&words, (core_str_t){clock, words_clock_text(shift->end_utc, VENUE_CALENDAR_UTC_OFFSET_S, clock, sizeof clock)});
    view_shifts_data(builder, VIEW_SHIFTS_KEY_TIME_WORDS, &words);
}

bool view_shifts_lost_night(const view_shifts_subject *subject, const shifts_event *event) {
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
    CORE_BUF_START(&words, place);
    rows_text_data(builder, VIEW_SHIFTS_KEY_POSITION, view_shifts_position_words(subject, position, &words));
}

static core_str_t view_shifts_identity(const shifts_person_shift *item, char place[MINE_TEXT_BYTES]) {
    char uuid[WORDS_UUID_BYTES];
    core_buf_t words;
    if (!core_buf_init(&words, place, MINE_TEXT_BYTES)) return (core_str_t){0};
    core_buf_put_str(&words, (core_str_t){uuid, words_uuid_text(item->event.identity, uuid, sizeof uuid)});
    core_buf_put_char(&words, '.');
    core_buf_put_u64(&words, item->shift.position);
    core_buf_put_char(&words, '.');
    core_buf_put_u64(&words, item->shift.slot);
    return core_buf_str(&words);
}

static void view_shifts_data_minutes(rows *builder, uint8_t key, int64_t utc) {
    int64_t local = utc % MINE_DAY_SECONDS + eutime_offset_s(utc, VENUE_CALENDAR_UTC_OFFSET_S);
    int64_t second = (local % MINE_DAY_SECONDS + MINE_DAY_SECONDS) % MINE_DAY_SECONDS;
    rows_unsigned_data(builder, key, (uint64_t)second / MINE_MINUTE_SECONDS);
}

__attribute__((noinline)) static void view_shifts_data_identity(rows *builder, const shifts_person_shift *item) {
    char place[MINE_TEXT_BYTES];
    rows_text_data(builder, VIEW_SHIFTS_KEY_ROW, view_shifts_identity(item, place));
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
    CORE_BUF_START(&words, place);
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
    CORE_BUF_START(&words, place);
    CORE_BUF_START(&position, numbered);
    core_buf_put_str(&words, core_str_from_cstr("You work: "));
    core_buf_put_str(&words, view_shifts_position_words(subject, item->shift.position, &position));
    if (item->event.state != SHIFTS_STATE_ORPHAN) view_shifts_put_hours(&words, &item->shift);
    view_shifts_data(builder, VIEW_SHIFTS_KEY_WORK_WORDS, &words);
}

static void view_shifts_data_note(rows *builder, const char *words) {
    rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE_NOTE);
    rows_text_data(builder, VIEW_SHIFTS_KEY_NOTE_TEXT, core_str_from_cstr(words));
}

static void view_shifts_put_overlap_title(core_buf_t *out, const shifts_person_shift *item, const shifts_person_shift *other) {
    if (memcmp(other->event.identity, item->event.identity, STAFF_ID_BYTES) == 0 || other->event.calendar == NULL) return;
    view_shifts_put_name(out, other->event.calendar->name, sizeof other->event.calendar->name);
}

__attribute__((noinline)) static void view_shifts_data_overlap(rows *builder, const shifts_person_shift *item, const shifts_person_shift *other) {
    char place[MINE_TEXT_BYTES];
    char clock[WORDS_CLOCK_BYTES];
    core_buf_t words;
    bool earlier = other->shift.start_utc <= item->shift.start_utc;
    int64_t moment = earlier ? other->shift.end_utc : other->shift.start_utc;
    CORE_BUF_START(&words, place);
    core_buf_put_str(&words, core_str_from_cstr("Overlaps "));
    size_t before = core_buf_len(&words);
    view_shifts_put_overlap_title(&words, item, other);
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

typedef struct view_shifts_mine_row {
    const shifts_person_shift *item;
    const shifts_person_shift *other;
    bool asked;
    bool leads;
    uint8_t reserved[6];
} view_shifts_mine_row;

static void view_shifts_data_event(rows *builder, const shifts_event *event) {
    char uuid[WORDS_UUID_BYTES];
    size_t length = words_uuid_text(event->identity, uuid, sizeof uuid);
    rows_text_data(builder, VIEW_SHIFTS_KEY_EVENT, (core_str_t){uuid, length});
    view_shifts_data_title(builder, event);
}

__attribute__((noinline)) static void view_shifts_put_mine_row(rows *builder, const view_shifts_subject *subject, const view_shifts_mine_row *row) {
    const shifts_person_shift *item = row->item;
    const char *state = view_shifts_state_word(&item->event);
    rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE);
    view_shifts_data_event(builder, &item->event);
    view_shifts_data_when(builder, subject, item);
    view_shifts_data_position(builder, subject, item->shift.position);
    view_shifts_data_identity(builder, item);
    view_shifts_data_clocks(builder, subject, item);
    rows_text_data(builder, VIEW_SHIFTS_KEY_STATE, core_str_from_cstr(state));
    if (row->asked) rows_unsigned_data(builder, VIEW_SHIFTS_KEY_OVERLAP, row->other != NULL ? 1u : 0u);
    view_shifts_data_link(builder, &item->event);
    view_shifts_data_work(builder, subject, item);
    view_shifts_facts(builder, subject, item, row->other);
    rows_unsigned_data(builder, VIEW_SHIFTS_KEY_LEADS, row->leads ? 1u : 0u);
    view_shifts_data_notes(builder, state);
    if (row->other != NULL) view_shifts_data_overlap(builder, item, row->other);
}

typedef struct view_shifts_mine_asked {
    const view_shifts_subject *subject;
    view_shifts_nights nights;
    uint32_t rows;
    bool only_next;
    uint8_t reserved[3];
    rows_start *start;
    view_shifts_overlaps *overlaps;
} view_shifts_mine_asked;

typedef struct view_shifts_mine_shown {
    size_t first;
    size_t end;
    size_t total;
} view_shifts_mine_shown;

static size_t view_shifts_lead_of(const view_shifts_scratch *scratch, size_t kept) {
    size_t index = 0;
    while (index < kept && view_shifts_state_word(&scratch->mine[index].event)[0] != 'p') index++;
    return index;
}

static size_t view_shifts_next_of(const view_shifts_subject *subject, size_t kept) {
    int32_t today = words_shown_day(subject->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    int32_t best_night = INT32_MAX;
    size_t best = kept;
    for (size_t index = 0; index < kept; index++) {
        const shifts_event *event = &subject->scratch->mine[index].event;
        int32_t night = view_shifts_night_of(event);
        if (night <= today || night >= best_night) continue;
        if (event->state == SHIFTS_STATE_ORPHAN && !view_shifts_lost_night(subject, event)) continue;
        best_night = night;
        best = index;
    }
    return best;
}

static size_t view_shifts_first_after(const view_shifts_scratch *scratch, size_t kept, rows_start *start) {
    char place[MINE_TEXT_BYTES];
    if (start == NULL || start->after.len == 0) return 0;
    start->before = 0;
    start->found = false;
    for (size_t index = 0; index < kept; index++) {
        if (!core_str_eq(view_shifts_identity(&scratch->mine[index], place), start->after)) continue;
        start->found = true;
        start->before = core_at_most_u32(index + 1, VIEW_SHIFTS_MINE_CAP);
        return index + 1;
    }
    return 0;
}

static view_shifts_mine_shown view_shifts_shown(const view_shifts_mine_asked *asked, size_t total) {
    const view_shifts_scratch *scratch = asked->subject->scratch;
    size_t kept = total < VIEW_SHIFTS_MINE_CAP ? total : VIEW_SHIFTS_MINE_CAP;
    if (asked->only_next) {
        size_t next = view_shifts_next_of(asked->subject, kept);
        size_t end = next < kept ? next + 1 : kept;
        return (view_shifts_mine_shown){.first = next, .end = end, .total = end};
    }
    size_t first = view_shifts_first_after(scratch, kept, asked->start);
    size_t end = kept - first < asked->rows ? kept : first + asked->rows;
    return (view_shifts_mine_shown){.first = first, .end = end, .total = total};
}

static void view_shifts_fill_mine_rows(rows *builder, const void *asked_rows) {
    const view_shifts_mine_asked *asked = asked_rows;
    view_shifts_scratch *scratch = asked->subject->scratch;
    scratch->walks = 0;
    scratch->compared = 0;
    bool upcoming = asked->nights.from_night == 0 && asked->nights.to_night == 0;
    size_t found = upcoming ? view_shifts_collect_upcoming(asked->subject, asked->nights.person)
                            : view_shifts_collect_days(asked->subject, &asked->nights);
    view_shifts_mine_shown shown = view_shifts_shown(asked, found + scratch->second);
    size_t lead = view_shifts_lead_of(scratch, shown.end);
    if (asked->overlaps != NULL) view_shifts_collect_others(asked->subject, asked->overlaps, shown.end);
    for (size_t index = shown.first; index < shown.end; index++) {
        const shifts_person_shift *item = &scratch->mine[index];
        view_shifts_mine_row row = {.item = item, .asked = asked->overlaps != NULL, .leads = index == lead};
        if (row.asked) row.other = view_shifts_overlapping(asked->subject, asked->overlaps, item);
        view_shifts_put_mine_row(builder, asked->subject, &row);
    }
    rows_rest(builder, VIEW_SHIFTS_SHAPE_MINE, shown.total - shown.end);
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
                                    .only_next = read->only_next, .start = read->start,
                                    .nights = {.person = read->person, .from_night = read->from_night, .to_night = read->to_night,
                                               .earlier = read->earlier}};
    rows_reply reply = {.fill = view_shifts_fill_mine_rows, .subject = &asked};
    return rows_collect(&reply, place, capacity, bytes);
}
