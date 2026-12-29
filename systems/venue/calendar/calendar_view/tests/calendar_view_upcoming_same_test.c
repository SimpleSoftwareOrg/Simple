#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/parse.h"
#include "lib/view/words/words.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_rows_kit.h"

enum { SAME_ROUNDS = 400, SAME_EVENTS = 24, SAME_HOUR = 3600, SAME_WORDS = 64, SAME_MONTH_TAIL = 4, SAME_STATES = 5, SAME_ROWS = 40 };

typedef struct same_cells {
    rows_data data;
    rows_place place;
    int64_t now_utc;
} same_cells;

static _Alignas(16) calendar_view_scratch same_scratch;
static calendar_view_kit_reply same_reply;
static uint32_t same_state = 2026u;

static int64_t same_draw(uint32_t bound) {
    same_state = same_state * 1103515245u + 12345u;
    return (same_state >> 8) % bound;
}

static const char *same_cell(const same_cells *cells, const char *name, char words[SAME_WORDS]) {
    char digits[ROWS_DIGITS_BYTES];
    core_str_t text = rows_data_text(&cells->data, cells->place, core_str_from_cstr(name), digits);
    (void)snprintf(words, SAME_WORDS, "%.*s", (int)text.len, text.len > 0 ? text.ptr : "");
    return words;
}

static bool same_is(const same_cells *cells, const char *name, const char *word) {
    char words[SAME_WORDS];
    return strcmp(same_cell(cells, name, words), word) == 0;
}

static int64_t same_number(const same_cells *cells, const char *name) {
    char words[SAME_WORDS];
    uint64_t value = 0;
    return core_parse_u64(core_str_from_cstr(same_cell(cells, name, words)), &value) ? (int64_t)value : -1;
}

static void same_day(const same_cells *cells, char shown[SAME_WORDS]) {
    char day[WORDS_DAY_BYTES];
    size_t length = words_day_text(same_number(cells, "night_day"), day, sizeof day);
    if (!same_is(cells, "week", "later")) length -= SAME_MONTH_TAIL;
    if (same_is(cells, "near", "tonight")) (void)snprintf(shown, SAME_WORDS, "Tonight");
    else if (same_is(cells, "near", "today")) (void)snprintf(shown, SAME_WORDS, "Today");
    else (void)snprintf(shown, SAME_WORDS, "%.*s", (int)length, day);
}

static void same_past_day(const same_cells *cells, char shown[SAME_WORDS]) {
    char day[WORDS_DAY_BYTES];
    char date[WORDS_DATE_BYTES];
    char today[WORDS_DATE_BYTES];
    int64_t night = same_number(cells, "night_day");
    size_t length = words_day_text(night, day, sizeof day);
    (void)words_date_text(night, date, sizeof date);
    (void)words_date_text(words_shown_day(cells->now_utc, VENUE_CALENDAR_UTC_OFFSET_S), today, sizeof today);
    bool this_year = memcmp(date, today, 4) == 0;
    (void)snprintf(shown, SAME_WORDS, this_year ? "%.*s" : "%.*s %.4s", (int)length, day, date);
}

static void same_clock(const same_cells *cells, char shown[SAME_WORDS]) {
    char clock[WORDS_CLOCK_BYTES];
    size_t length = words_clock_text(same_number(cells, "start_at"), VENUE_CALENDAR_UTC_OFFSET_S, clock, sizeof clock);
    (void)snprintf(shown, SAME_WORDS, "%.*s", (int)length, clock);
}

static void same_end(const same_cells *cells, char shown[SAME_WORDS]) {
    static const char *const states[SAME_STATES][2] = {{"draft", "Draft, not public"}, {"completed", "Over"}, {"cancelled", "Cancelled"},
                                                       {"hidden", "Not public"}, {"sold_out", "Sold out"}};
    char clock[SAME_WORDS];
    same_clock(cells, clock);
    (void)snprintf(shown, SAME_WORDS, "%.6s%.32s", same_is(cells, "from_before", "1") ? "since " : "", clock);
    for (uint32_t index = 0; index < SAME_STATES; index++) {
        if (same_is(cells, "state", states[index][0])) (void)snprintf(shown, SAME_WORDS, "%s", states[index][1]);
    }
}

static const char *same_heading(const same_cells *cells) {
    if (!same_is(cells, "week_first", "1")) return "";
    if (same_is(cells, "week", "this")) return "begins_this";
    return same_is(cells, "week", "next") ? "begins_next" : "begins_later";
}

static bool same_begins(const same_cells *cells, uint16_t shape) {
    static const rows_field text = {.name = "text", .kind = ROWS_COLUMN_WORDS, .key = CALENDAR_VIEW_KEY_TEXT};
    rows_field column = text;
    rows_place place = {0};
    rows_data inner;
    column.shape = shape & UINT8_MAX;
    rows_table table = {.columns = &column, .shape = shape & UINT8_MAX, .column_count = 1};
    return rows_data_open(&inner, cells->data.tail + cells->place.start, cells->place.end - cells->place.start, &table) &&
           rows_data_next(&inner, &place);
}

static const char *same_headed(const same_cells *cells) {
    if (same_begins(cells, CALENDAR_VIEW_SHAPE_UPCOMING_THIS_WEEK)) return "begins_this";
    if (same_begins(cells, CALENDAR_VIEW_SHAPE_UPCOMING_NEXT_WEEK)) return "begins_next";
    return same_begins(cells, CALENDAR_VIEW_SHAPE_UPCOMING_LATER) ? "begins_later" : "";
}

static void same_check_coming(ctest_t *test, const same_cells *cells) {
    char facts[SAME_WORDS];
    char words[SAME_WORDS];
    same_day(cells, facts);
    CHECK_EQ_STR(test, facts, same_cell(cells, "day_short", words));
    same_end(cells, facts);
    CHECK_EQ_STR(test, facts, same_cell(cells, "end_words", words));
    CHECK_EQ_STR(test, same_heading(cells), same_headed(cells));
}

static void same_check_past(ctest_t *test, const same_cells *cells) {
    char facts[SAME_WORDS];
    char words[SAME_WORDS];
    same_past_day(cells, facts);
    CHECK_EQ_STR(test, facts, same_cell(cells, "day_short", words));
    same_clock(cells, facts);
    CHECK_EQ_STR(test, facts, same_cell(cells, "end_words", words));
}

static void same_check_link(ctest_t *test, const same_cells *cells) {
    char link[SAME_WORDS];
    CHECK(test, same_is(cells, "to_night", same_cell(cells, "to", link)));
}

static uint32_t same_check(ctest_t *test, int64_t now_utc, uint8_t days) {
    calendar_view_upcoming_read read = {.calendar = vb_staged(), .scratch = &same_scratch, .now_utc = now_utc, .rows = SAME_ROWS, .days = days};
    static same_cells cells;
    uint32_t seen = 0;
    cells = (same_cells){.now_utc = now_utc};
    CHECK(test, calendar_view_upcoming_collect(&read, same_reply.place, sizeof same_reply.place, &same_reply.bytes));
    CHECK(test, rows_data_open(&cells.data, same_reply.place, same_reply.bytes, &calendar_view_upcoming_table));
    while (rows_data_next(&cells.data, &cells.place)) {
        same_check_link(test, &cells);
        if (days == CALENDAR_VIEW_PAST_DAYS) same_check_past(test, &cells);
        else same_check_coming(test, &cells);
        seen++;
    }
    return seen;
}

static bool same_book(int64_t base) {
    if (!vb_standard()) return false;
    for (unsigned number = 1; number <= SAME_EVENTS; number++) {
        int64_t start = base + same_draw(40 * 48) * (SAME_HOUR / 2);
        venue_calendar_entry *entry = vb_event(number, start, start + (1 + same_draw(40)) * SAME_HOUR, "Drawn");
        if (entry == NULL) return false;
        entry->core.status = (uint8_t)(same_draw(3) == 0 ? same_draw(SAME_STATES) : 1);
        entry->core.flags = (uint8_t)same_draw(2);
    }
    return calendar_view_vb_publish() == EVTEST_OK;
}

static void t_the_facts_give_the_words_the_columns_gave(ctest_t *test) {
    static const char *const bases[3] = {"2026-12-14 00:00:00", "2027-03-14 00:00:00", "2027-10-14 00:00:00"};
    uint32_t coming = 0;
    uint32_t past = 0;
    for (uint32_t round = 0; round < SAME_ROUNDS; round++) {
        int64_t base = calendar_view_kit_local(bases[round % 3u]);
        int64_t now_utc = base + same_draw(40 * 24 * 4) * (SAME_HOUR / 4);
        CHECK(test, same_book(base));
        coming += same_check(test, now_utc, CALENDAR_VIEW_FROM_THIS_DAY);
        coming += same_check(test, now_utc, CALENDAR_VIEW_LATER_DAYS);
        past += same_check(test, now_utc, CALENDAR_VIEW_PAST_DAYS);
    }
    CHECK(test, coming > SAME_ROUNDS && past > SAME_ROUNDS);
}

CTEST_SUITE("calendar_view_upcoming_same", {"the_facts_give_the_words_the_columns_gave", t_the_facts_give_the_words_the_columns_gave})
