#include <string.h>

#include "apps/club/face/month/month.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum { TEST_PLACE_BYTES = 65488, TEST_ROW_CAP = 64 };

typedef struct test_row_spec {
    const char *event;
    const char *title;
    const char *start;
    const char *state;
    const char *state_words;
    const char *link;
    int32_t day;
    uint8_t reserved[4];
} test_row_spec;

typedef struct test_src_spec {
    const test_row_spec *rows;
    uint32_t count;
    uint32_t rest;
} test_src_spec;

typedef struct test_entry_view {
    char entry_id[48];
    char day[16];
    char text[224];
    char time[24];
    char state[48];
    char link[48];
} test_entry_view;

typedef struct test_month_view {
    char headline[80];
    char today[16];
    char chosen[16];
    char empty_words[80];
    char trouble[80];
    test_entry_view entries[TEST_ROW_CAP];
    uint32_t entry_count;
    uint32_t trouble_count;
    uint32_t outer_count;
    uint8_t reserved[4];
} test_month_view;

static const rows_field test_entry_fields[] = {
    {.name = "id", .shape = 2, .key = 1, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "day", .shape = 2, .key = 6, .kind = ROWS_COLUMN_WORDS},
    {.name = "text", .shape = 2, .key = 7, .kind = ROWS_COLUMN_WORDS},
    {.name = "time", .shape = 2, .key = 8, .kind = ROWS_COLUMN_WORDS},
    {.name = "state", .shape = 2, .key = 9, .kind = ROWS_COLUMN_WORDS},
    {.name = "to", .shape = 2, .key = 10, .kind = ROWS_COLUMN_LINK,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Open", .thing = "night"},
};
static const rows_table test_entry_table = {.columns = test_entry_fields, .shape = 2, .column_count = 6};

static const rows_field test_trouble_fields[] = {
    {.name = "id", .shape = 3, .key = 1, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "text", .shape = 3, .key = 7, .kind = ROWS_COLUMN_WORDS},
};
static const rows_table test_trouble_table = {.columns = test_trouble_fields, .shape = 3, .column_count = 2};

static unsigned char test_coming_buf[TEST_PLACE_BYTES];
static unsigned char test_past_buf[TEST_PLACE_BYTES];
static unsigned char test_out_buf[TEST_PLACE_BYTES];
static test_month_view test_view;

static int32_t test_day(const char *iso) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(iso), &day)) return 0;
    return day;
}

static int64_t test_utc(const char *iso, int32_t hour, int32_t minute) {
    return eutime_local_to_utc(test_day(iso), hour * 3600 + minute * 60, VENUE_CALENDAR_UTC_OFFSET_S);
}

static void test_put_upcoming(rows *builder, const void *subject) {
    const test_src_spec *spec = subject;
    for (uint32_t index = 0; index < spec->count; index++) {
        const test_row_spec *item = &spec->rows[index];
        rows_begin(builder, CALENDAR_VIEW_SHAPE_UPCOMING);
        rows_text_data(builder, CALENDAR_VIEW_KEY_EVENT, core_str_from_cstr(item->event));
        rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr(item->event));
        rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE, core_str_from_cstr(item->title));
        rows_text_data(builder, CALENDAR_VIEW_KEY_START, core_str_from_cstr(item->start));
        rows_text_data(builder, CALENDAR_VIEW_KEY_STATE, core_str_from_cstr(item->state));
        rows_text_data(builder, CALENDAR_VIEW_KEY_STATE_WORDS, core_str_from_cstr(item->state_words));
        rows_text_data(builder, CALENDAR_VIEW_KEY_TO, core_str_from_cstr(item->link));
        if (item->day < 0) rows_signed_data(builder, CALENDAR_VIEW_KEY_NIGHT, item->day);
        else rows_unsigned_data(builder, CALENDAR_VIEW_KEY_NIGHT, (uint64_t)item->day);
    }
    if (spec->rest > 0) rows_rest(builder, CALENDAR_VIEW_SHAPE_UPCOMING, spec->rest);
}

static void test_copy_cell(char *dest, size_t capacity, core_str_t value) {
    size_t len = value.len < capacity - 1u ? value.len : capacity - 1u;
    if (len > 0) memcpy(dest, value.ptr, len);
    dest[len] = '\0';
}

static void test_read_entries(const rows_data *outer, rows_place root) {
    rows_data inner;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    if (!rows_data_open(&inner, outer->tail + root.start, root.end - root.start, &test_entry_table)) return;
    while (rows_data_next(&inner, &place) && test_view.entry_count < TEST_ROW_CAP) {
        test_entry_view *entry = &test_view.entries[test_view.entry_count++];
        test_copy_cell(entry->entry_id, sizeof entry->entry_id, rows_data_text(&inner, place, core_str_from_cstr("id"), digits));
        test_copy_cell(entry->day, sizeof entry->day, rows_data_text(&inner, place, core_str_from_cstr("day"), digits));
        test_copy_cell(entry->text, sizeof entry->text, rows_data_text(&inner, place, core_str_from_cstr("text"), digits));
        test_copy_cell(entry->time, sizeof entry->time, rows_data_text(&inner, place, core_str_from_cstr("time"), digits));
        test_copy_cell(entry->state, sizeof entry->state, rows_data_text(&inner, place, core_str_from_cstr("state"), digits));
        test_copy_cell(entry->link, sizeof entry->link, rows_data_text(&inner, place, core_str_from_cstr("to"), digits));
    }
}

static void test_read_troubles(const rows_data *outer, rows_place root) {
    rows_data inner;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    if (!rows_data_open(&inner, outer->tail + root.start, root.end - root.start, &test_trouble_table)) return;
    while (rows_data_next(&inner, &place)) {
        if (test_view.trouble_count == 0) {
            test_copy_cell(test_view.trouble, sizeof test_view.trouble, rows_data_text(&inner, place, core_str_from_cstr("text"), digits));
        }
        test_view.trouble_count += 1u;
    }
}

typedef struct test_run_ask {
    const test_src_spec *coming;
    const test_src_spec *past;
    int64_t now_utc;
    uint8_t coming_state;
    uint8_t past_state;
    bool coming_cut;
    bool past_cut;
    uint8_t reserved[4];
} test_run_ask;

static bool test_open_source(const test_src_spec *spec, unsigned char *buf, rows_data *out_data) {
    uint32_t bytes = 0;
    if (spec == NULL) return true;
    rows_reply reply = {.fill = test_put_upcoming, .subject = spec};
    if (!rows_collect(&reply, buf, TEST_PLACE_BYTES, &bytes)) return false;
    return rows_data_open(out_data, buf, bytes, &calendar_view_upcoming_table);
}

static void test_read_outer(const rows_data *out_data) {
    rows_place root = {0};
    char digits[ROWS_DIGITS_BYTES];
    while (rows_data_next(out_data, &root)) {
        test_view.outer_count += 1u;
        test_copy_cell(test_view.headline, sizeof test_view.headline, rows_data_text(out_data, root, core_str_from_cstr("headline"), digits));
        test_copy_cell(test_view.today, sizeof test_view.today, rows_data_text(out_data, root, core_str_from_cstr("today"), digits));
        test_copy_cell(test_view.chosen, sizeof test_view.chosen, rows_data_text(out_data, root, core_str_from_cstr("chosen"), digits));
        test_copy_cell(test_view.empty_words, sizeof test_view.empty_words,
                       rows_data_text(out_data, root, core_str_from_cstr("empty_words"), digits));
        test_read_entries(out_data, root);
        test_read_troubles(out_data, root);
    }
}

static bool test_run(const test_run_ask *run_ask) {
    rows_data coming_data = {0};
    rows_data past_data = {0};
    rows_data out_data = {0};
    uint32_t out_bytes = 0;
    memset(&test_view, 0, sizeof test_view);
    if (!test_open_source(run_ask->coming, test_coming_buf, &coming_data)) return false;
    if (!test_open_source(run_ask->past, test_past_buf, &past_data)) return false;
    month_ask ask = {.coming = run_ask->coming != NULL ? &coming_data : NULL,
                     .past = run_ask->past != NULL ? &past_data : NULL,
                     .now_utc = run_ask->now_utc, .coming_state = run_ask->coming_state, .past_state = run_ask->past_state,
                     .coming_cut = run_ask->coming_cut, .past_cut = run_ask->past_cut};
    if (!month_join(&ask, test_out_buf, sizeof test_out_buf, &out_bytes)) return false;
    if (!rows_data_open(&out_data, test_out_buf, out_bytes, &month_table)) return false;
    test_read_outer(&out_data);
    return true;
}

static bool test_run_both(const test_src_spec *coming, const test_src_spec *past, int64_t now_utc) {
    test_run_ask ask = {.coming = coming, .past = past, .now_utc = now_utc, .coming_state = MONTH_READ, .past_state = MONTH_READ};
    return test_run(&ask);
}

static test_row_spec test_make(const char *event, const char *title, const char *iso, const char *state) {
    static char links[TEST_ROW_CAP][24];
    static uint32_t next;
    uint32_t slot = next % TEST_ROW_CAP;
    const char *state_words = "";
    if (strcmp(state, "cancelled") == 0) state_words = "Cancelled";
    if (strcmp(state, "draft") == 0) state_words = "Draft, not public";
    if (strcmp(state, "hidden") == 0) state_words = "Not public";
    if (strcmp(state, "sold_out") == 0) state_words = "Sold out";
    if (strcmp(state, "completed") == 0) state_words = "Over";
    next += 1u;
    core_buf_t buf;
    (void)core_buf_init(&buf, links[slot], sizeof links[slot]);
    core_buf_put_str(&buf, core_str_from_cstr("night:"));
    core_buf_put_str(&buf, core_str_from_cstr(iso));
    return (test_row_spec){.event = event, .title = title, .start = "22:00", .state = state, .state_words = state_words,
                           .link = core_buf_cstr(&buf), .day = test_day(iso)};
}

static void t_table_is_sound_and_told(ctest_t *test) {
    CHECK(test, rows_table_sound(&month_table));
    CHECK(test, rows_table_told(&month_table));
}

static void t_the_headline_counts_nights_not_events(ctest_t *test) {
    int64_t now = test_utc("2027-01-16", 19, 20);
    static test_row_spec eight[8];
    eight[0] = test_make("e1", "One", "2027-01-16", "open");
    eight[1] = test_make("e2", "Two", "2027-01-16", "open");
    eight[2] = test_make("e3", "Three", "2027-01-17", "open");
    eight[3] = test_make("e4", "Four", "2027-01-18", "sold_out");
    eight[4] = test_make("e5", "Five", "2027-01-19", "open");
    eight[5] = test_make("e6", "Six", "2027-01-20", "open");
    eight[6] = test_make("e7", "Seven", "2027-01-21", "open");
    eight[7] = test_make("e8", "Eight", "2027-01-22", "open");
    test_src_spec empty = {0};
    test_src_spec coming = {.rows = eight, .count = 8};
    CHECK(test, test_run_both(&coming, &empty, now));
    CHECK_EQ_STR(test, test_view.headline, "7 nights to come");
    CHECK_EQ_U64(test, test_view.entry_count, 8);
    coming.count = 1;
    CHECK(test, test_run_both(&coming, &empty, now));
    CHECK_EQ_STR(test, test_view.headline, "1 night to come");
    coming.count = 0;
    CHECK(test, test_run_both(&coming, &empty, now));
    CHECK_EQ_STR(test, test_view.headline, "No nights to come");
}

static void t_a_cancelled_night_or_a_draft_is_shown_but_not_counted(ctest_t *test) {
    int64_t now = test_utc("2027-01-16", 19, 20);
    test_row_spec rows[4] = {
        test_make("e1", "Open", "2027-01-16", "open"),
        test_make("e2", "Cancel", "2027-01-17", "cancelled"),
        test_make("e3", "Draft", "2027-01-18", "draft"),
        test_make("e4", "Hidden", "2027-01-19", "hidden"),
    };
    test_src_spec empty = {0};
    test_src_spec coming = {.rows = rows, .count = 4};
    CHECK(test, test_run_both(&coming, &empty, now));
    CHECK_EQ_STR(test, test_view.headline, "1 night to come");
    CHECK_EQ_U64(test, test_view.entry_count, 4);
    CHECK_EQ_STR(test, test_view.entries[1].state, "Cancelled");
    CHECK_EQ_STR(test, test_view.entries[2].state, "Draft, not public");
    CHECK_EQ_STR(test, test_view.entries[3].state, "Not public");
}

static void t_before_seven_in_the_morning_it_is_still_yesterday(ctest_t *test) {
    test_src_spec empty = {0};
    CHECK(test, test_run_both(&empty, &empty, test_utc("2027-01-17", 6, 59)));
    CHECK_EQ_STR(test, test_view.today, "2027-01-16");
    CHECK_EQ_STR(test, test_view.chosen, "2027-01-16");
    CHECK(test, test_run_both(&empty, &empty, test_utc("2027-01-17", 7, 0)));
    CHECK_EQ_STR(test, test_view.today, "2027-01-17");
    CHECK_EQ_STR(test, test_view.chosen, "2027-01-17");
}

static void t_an_event_in_both_reads_stands_once(ctest_t *test) {
    int64_t now = test_utc("2027-01-16", 19, 20);
    test_row_spec coming_rows[1] = {test_make("same", "From Coming", "2027-01-16", "open")};
    test_row_spec past_rows[1] = {test_make("same", "From Past", "2027-01-16", "completed")};
    test_src_spec coming = {.rows = coming_rows, .count = 1};
    test_src_spec past = {.rows = past_rows, .count = 1};
    CHECK(test, test_run_both(&coming, &past, now));
    CHECK_EQ_U64(test, test_view.entry_count, 1);
    CHECK_EQ_STR(test, test_view.entries[0].text, "From Coming");
    CHECK_EQ_STR(test, test_view.entries[0].state, "");
}

static void t_the_past_stands_oldest_first(ctest_t *test) {
    int64_t now = test_utc("2027-01-16", 19, 20);
    test_row_spec past_rows[3] = {
        test_make("p3", "Third", "2027-01-14", "completed"),
        test_make("p2", "Second", "2027-01-12", "completed"),
        test_make("p1", "First", "2027-01-10", "completed"),
    };
    test_row_spec coming_rows[2] = {
        test_make("c1", "Fourth", "2027-01-16", "open"),
        test_make("c2", "Fifth", "2027-01-20", "open"),
    };
    test_src_spec coming = {.rows = coming_rows, .count = 2};
    test_src_spec past = {.rows = past_rows, .count = 3};
    CHECK(test, test_run_both(&coming, &past, now));
    CHECK_EQ_U64(test, test_view.entry_count, 5);
    CHECK_EQ_STR(test, test_view.entries[0].day, "2027-01-10");
    CHECK_EQ_STR(test, test_view.entries[1].day, "2027-01-12");
    CHECK_EQ_STR(test, test_view.entries[2].day, "2027-01-14");
    CHECK_EQ_STR(test, test_view.entries[3].day, "2027-01-16");
    CHECK_EQ_STR(test, test_view.entries[4].day, "2027-01-20");
    for (uint32_t index = 1; index < test_view.entry_count; index++) {
        CHECK(test, strcmp(test_view.entries[index - 1u].day, test_view.entries[index].day) <= 0);
    }
}

static void t_the_chosen_day_is_the_next_night_that_takes_place(ctest_t *test) {
    int64_t now = test_utc("2027-01-16", 19, 20);
    test_row_spec rows[2] = {
        test_make("c1", "Off", "2027-01-21", "cancelled"),
        test_make("c2", "On", "2027-01-22", "open"),
    };
    test_src_spec empty = {0};
    test_src_spec coming = {.rows = rows, .count = 2};
    CHECK(test, test_run_both(&coming, &empty, now));
    CHECK_EQ_STR(test, test_view.chosen, "2027-01-22");
    coming.count = 1;
    CHECK(test, test_run_both(&coming, &empty, now));
    CHECK_EQ_STR(test, test_view.chosen, "2027-01-16");
}

static void t_a_failed_read_is_said_and_never_looks_calm(ctest_t *test) {
    int64_t now = test_utc("2027-01-16", 19, 20);
    test_row_spec past_rows[1] = {test_make("p1", "Older", "2027-01-10", "completed")};
    test_row_spec coming_rows[1] = {test_make("c1", "Next", "2027-01-20", "open")};
    test_src_spec coming = {.rows = coming_rows, .count = 1};
    test_src_spec past = {.rows = past_rows, .count = 1};
    test_run_ask ask = {.coming = &coming, .past = &past, .now_utc = now, .coming_state = MONTH_FAILED, .past_state = MONTH_READ};
    CHECK(test, test_run(&ask));
    CHECK_EQ_STR(test, test_view.headline, "The coming nights could not be read just now.");
    CHECK_EQ_STR(test, test_view.chosen, "2027-01-16");
    CHECK_EQ_U64(test, test_view.entry_count, 1);
    CHECK_EQ_U64(test, test_view.trouble_count, 0);
    CHECK_EQ_STR(test, test_view.empty_words, "No event on this day.");
    ask = (test_run_ask){.coming = &coming, .past = &past, .now_utc = now, .coming_state = MONTH_READ, .past_state = MONTH_FAILED};
    CHECK(test, test_run(&ask));
    CHECK_EQ_STR(test, test_view.headline, "1 night to come");
    CHECK_EQ_U64(test, test_view.trouble_count, 1);
    CHECK_EQ_STR(test, test_view.trouble, "The earlier nights could not be read just now.");
    CHECK_EQ_STR(test, test_view.empty_words, "No event shown for this day. Older nights may be missing.");
    ask = (test_run_ask){.coming = &coming, .past = &past, .now_utc = now, .coming_state = MONTH_FAILED, .past_state = MONTH_FAILED};
    CHECK(test, test_run(&ask));
    CHECK_EQ_STR(test, test_view.headline, "The coming nights could not be read just now.");
    CHECK_EQ_STR(test, test_view.trouble, "The earlier nights could not be read just now.");
    CHECK_EQ_U64(test, test_view.entry_count, 0);
}

static void t_forty_and_more_say_more_than(ctest_t *test) {
    static test_row_spec rows[40];
    static char ids[40][12];
    static char dates[40][12];
    int64_t now = test_utc("2027-01-16", 19, 20);
    int32_t start = test_day("2027-01-16");
    for (uint32_t index = 0; index < 40; index++) {
        core_buf_t id_buf;
        (void)core_buf_init(&id_buf, ids[index], sizeof ids[index]);
        core_buf_put_str(&id_buf, core_str_from_cstr("ev"));
        core_buf_put_u64(&id_buf, index + 1u);
        size_t len = words_date_text(start + (int32_t)index, dates[index], 10);
        dates[index][len] = '\0';
        rows[index] = test_make(core_buf_cstr(&id_buf), "Night", dates[index], "open");
    }
    test_src_spec coming = {.rows = rows, .count = 40, .rest = 3};
    test_src_spec empty = {0};
    CHECK(test, test_run_both(&coming, &empty, now));
    CHECK_EQ_STR(test, test_view.headline, "More than 40 nights to come");
    CHECK_EQ_U64(test, test_view.entry_count, 40);
}

static void t_a_read_that_was_cut_before_it_came_here_is_said(ctest_t *test) {
    int64_t now = test_utc("2027-01-15", 19, 20);
    test_row_spec row = test_make("ev1", "Night", "2027-01-16", "open");
    test_src_spec coming = {.rows = &row, .count = 1};
    test_src_spec past = {0};
    test_run_ask ask = {.coming = &coming, .past = &past, .now_utc = now, .coming_state = MONTH_READ, .past_state = MONTH_READ, .coming_cut = true};
    CHECK(test, test_run(&ask));
    CHECK_EQ_STR(test, test_view.headline, "More than 1 night to come");
    CHECK_EQ_STR(test, test_view.empty_words, "No event on this day.");
    ask.coming_cut = false;
    ask.past_cut = true;
    CHECK(test, test_run(&ask));
    CHECK_EQ_STR(test, test_view.headline, "1 night to come");
    CHECK_EQ_STR(test, test_view.empty_words, "No event shown for this day. Older nights may be missing.");
}

static void test_fill_long_title(char out[200]) {
    size_t pos = 0;
    while (pos + 2u < 199u) {
        out[pos++] = (char)0xC3;
        out[pos++] = (char)0xA9;
    }
    out[pos++] = 'X';
    out[pos] = '\0';
}

static void t_sixty_entries_fit_the_page(ctest_t *test) {
    static test_row_spec coming_rows[40];
    static test_row_spec past_rows[20];
    static char ids[60][12];
    static char dates[60][12];
    static char long_title[200];
    test_fill_long_title(long_title);
    int64_t now = test_utc("2027-01-16", 19, 20);
    int32_t start = test_day("2027-01-16");
    for (uint32_t index = 0; index < 60; index++) {
        core_buf_t id_buf;
        (void)core_buf_init(&id_buf, ids[index], sizeof ids[index]);
        core_buf_put_str(&id_buf, core_str_from_cstr("lg"));
        core_buf_put_u64(&id_buf, index + 1u);
        int32_t day = index < 20 ? start - 20 + (int32_t)index : start + (int32_t)(index - 20);
        size_t len = words_date_text(day, dates[index], 10);
        dates[index][len] = '\0';
        test_row_spec item = test_make(core_buf_cstr(&id_buf), long_title, dates[index], "open");
        if (index < 20) past_rows[19u - index] = item;
        else coming_rows[index - 20u] = item;
    }
    test_src_spec coming = {.rows = coming_rows, .count = 40};
    test_src_spec past = {.rows = past_rows, .count = 20};
    CHECK(test, test_run_both(&coming, &past, now));
    CHECK_EQ_U64(test, test_view.entry_count, 60);
    CHECK_EQ_STR(test, test_view.headline, "40 nights to come");
    CHECK_EQ_STR(test, test_view.entries[0].text, long_title);
    CHECK_EQ_STR(test, test_view.entries[59].text, long_title);
}

static void t_the_clock_change_keeps_the_day(ctest_t *test) {
    test_src_spec empty = {0};
    CHECK(test, test_run_both(&empty, &empty, test_utc("2027-03-28", 6, 59)));
    CHECK_EQ_STR(test, test_view.today, "2027-03-27");
    CHECK(test, test_run_both(&empty, &empty, test_utc("2027-03-28", 7, 0)));
    CHECK_EQ_STR(test, test_view.today, "2027-03-28");
    CHECK(test, test_run_both(&empty, &empty, test_utc("2027-10-31", 6, 59)));
    CHECK_EQ_STR(test, test_view.today, "2027-10-30");
    CHECK(test, test_run_both(&empty, &empty, test_utc("2027-10-31", 7, 0)));
    CHECK_EQ_STR(test, test_view.today, "2027-10-31");
}

static void t_invalid_rows_are_left_out_and_since_is_stripped(ctest_t *test) {
    int64_t now = test_utc("2027-01-16", 19, 20);
    test_row_spec rows[5] = {
        {.event = "", .title = "NoId", .start = "22:00", .state = "open", .state_words = "", .link = "night:2027-01-16", .day = test_day("2027-01-16")},
        {.event = "e2", .title = "", .start = "22:00", .state = "open", .state_words = "", .link = "night:2027-01-16", .day = test_day("2027-01-16")},
        {.event = "e3", .title = "NoLink", .start = "22:00", .state = "open", .state_words = "", .link = "", .day = test_day("2027-01-16")},
        {.event = "e4", .title = "BadDay", .start = "22:00", .state = "open", .state_words = "", .link = "night:2027-01-16", .day = WORDS_LAST_DAY + 1},
        {.event = "e5", .title = "Running", .start = "since 23:00", .state = "open", .state_words = "", .link = "night:2027-01-16",
         .day = test_day("2027-01-16")},
    };
    test_src_spec coming = {.rows = rows, .count = 5};
    test_src_spec empty = {0};
    CHECK(test, test_run_both(&coming, &empty, now));
    CHECK_EQ_U64(test, test_view.entry_count, 1);
    CHECK_EQ_STR(test, test_view.headline, "1 night to come");
    CHECK_EQ_STR(test, test_view.entries[0].time, "23:00");
}

CTEST_SUITE("month",
            {"table_is_sound_and_told", t_table_is_sound_and_told},
            {"the_headline_counts_nights_not_events", t_the_headline_counts_nights_not_events},
            {"a_cancelled_night_or_a_draft_is_shown_but_not_counted", t_a_cancelled_night_or_a_draft_is_shown_but_not_counted},
            {"before_seven_in_the_morning_it_is_still_yesterday", t_before_seven_in_the_morning_it_is_still_yesterday},
            {"an_event_in_both_reads_stands_once", t_an_event_in_both_reads_stands_once},
            {"a_read_that_was_cut_before_it_came_here_is_said", t_a_read_that_was_cut_before_it_came_here_is_said},
            {"the_past_stands_oldest_first", t_the_past_stands_oldest_first},
            {"the_chosen_day_is_the_next_night_that_takes_place", t_the_chosen_day_is_the_next_night_that_takes_place},
            {"a_failed_read_is_said_and_never_looks_calm", t_a_failed_read_is_said_and_never_looks_calm},
            {"forty_and_more_say_more_than", t_forty_and_more_say_more_than},
            {"sixty_entries_fit_the_page", t_sixty_entries_fit_the_page},
            {"the_clock_change_keeps_the_day", t_the_clock_change_keeps_the_day},
            {"invalid_rows_are_left_out_and_since_is_stripped", t_invalid_rows_are_left_out_and_since_is_stripped})
