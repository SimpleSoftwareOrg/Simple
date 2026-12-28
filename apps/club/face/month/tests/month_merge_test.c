#include <string.h>

#include "apps/club/face/month/month.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum { MERGE_PLACE_BYTES = 65488, MERGE_ROW_CAP = 64 };

typedef struct merge_row_spec {
    const char *event;
    const char *title;
    const char *start;
    const char *state;
    const char *state_words;
    const char *link;
    int32_t day;
    uint8_t reserved[4];
} merge_row_spec;

typedef struct merge_src_spec {
    const merge_row_spec *rows;
    uint32_t count;
} merge_src_spec;

typedef struct merge_entry_view {
    char entry_id[48];
    char day[16];
    char text[64];
} merge_entry_view;

typedef struct merge_later_view {
    char entry_id[48];
    char text[64];
    char day[16];
    char time[32];
    char link[32];
} merge_later_view;

typedef struct merge_month_view {
    char after[48];
    merge_later_view later[MERGE_ROW_CAP];
    uint32_t after_count;
    uint32_t later_count;
    char headline[80];
    char chosen[16];
    merge_entry_view entries[MERGE_ROW_CAP];
    uint32_t entry_count;
    uint8_t reserved[4];
} merge_month_view;

static const rows_field merge_entry_fields[] = {
    {.name = "id", .shape = 2, .key = 1, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "day", .shape = 2, .key = 6, .kind = ROWS_COLUMN_WORDS},
    {.name = "text", .shape = 2, .key = 7, .kind = ROWS_COLUMN_WORDS},
    {.name = "time", .shape = 2, .key = 8, .kind = ROWS_COLUMN_WORDS},
    {.name = "state", .shape = 2, .key = 9, .kind = ROWS_COLUMN_WORDS},
    {.name = "to", .shape = 2, .key = 10, .kind = ROWS_COLUMN_LINK,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Open", .thing = "night"},
};
static const rows_table merge_entry_table = {.columns = merge_entry_fields, .shape = 2, .column_count = 6};

static const rows_field merge_after_fields[] = {
    {.name = "id", .shape = 4, .key = 1, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "text", .shape = 4, .key = 7, .kind = ROWS_COLUMN_WORDS},
};
static const rows_table merge_after_table = {.columns = merge_after_fields, .shape = 4, .column_count = 2};
static const rows_field merge_later_fields[] = {
    {.name = "id", .shape = 5, .key = 1, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "day", .shape = 5, .key = 6, .kind = ROWS_COLUMN_WORDS},
    {.name = "text", .shape = 5, .key = 7, .kind = ROWS_COLUMN_WORDS},
    {.name = "time", .shape = 5, .key = 8, .kind = ROWS_COLUMN_WORDS},
    {.name = "to", .shape = 5, .key = 10, .kind = ROWS_COLUMN_LINK,
     .rank = ROWS_RANK_ALWAYS, .class = ROWS_CLASS_OPEN, .label = "Open", .thing = "night"},
};
static const rows_table merge_later_table = {.columns = merge_later_fields, .shape = 5, .column_count = 5};

static unsigned char merge_coming_buf[MERGE_PLACE_BYTES];
static unsigned char merge_past_buf[MERGE_PLACE_BYTES];
static unsigned char merge_out_buf[MERGE_PLACE_BYTES];
static merge_month_view merge_view;

static int32_t merge_day(const char *iso) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(iso), &day)) return 0;
    return day;
}

static int64_t merge_utc(const char *iso, int32_t hour, int32_t minute) {
    return eutime_local_to_utc(merge_day(iso), hour * 3600 + minute * 60, VENUE_CALENDAR_UTC_OFFSET_S);
}

static void merge_put_upcoming(rows *builder, const void *subject) {
    const merge_src_spec *spec = subject;
    for (uint32_t index = 0; index < spec->count; index++) {
        const merge_row_spec *item = &spec->rows[index];
        rows_begin(builder, CALENDAR_VIEW_SHAPE_UPCOMING);
        rows_text_data(builder, CALENDAR_VIEW_KEY_EVENT, core_str_from_cstr(item->event));
        rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr(item->event));
        rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE, core_str_from_cstr(item->title));
        rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE_SHORT, core_str_from_cstr(item->title));
        rows_text_data(builder, CALENDAR_VIEW_KEY_END_WORDS, core_str_from_cstr(item->state_words[0] != '\0' ? item->state_words : item->start));
        rows_text_data(builder, CALENDAR_VIEW_KEY_START, core_str_from_cstr(item->start));
        rows_text_data(builder, CALENDAR_VIEW_KEY_STATE, core_str_from_cstr(item->state));
        rows_text_data(builder, CALENDAR_VIEW_KEY_STATE_WORDS, core_str_from_cstr(item->state_words));
        rows_text_data(builder, CALENDAR_VIEW_KEY_TO, core_str_from_cstr(item->link));
        rows_unsigned_data(builder, CALENDAR_VIEW_KEY_NIGHT, (uint64_t)item->day);
    }
}

static void merge_copy(char *dest, size_t capacity, core_str_t value) {
    size_t len = value.len < capacity - 1u ? value.len : capacity - 1u;
    if (len > 0) memcpy(dest, value.ptr, len);
    dest[len] = '\0';
}

static void merge_read_entries(const rows_data *outer, rows_place root) {
    rows_data inner;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    if (!rows_data_open(&inner, outer->tail + root.start, root.end - root.start, &merge_entry_table)) return;
    while (rows_data_next(&inner, &place) && merge_view.entry_count < MERGE_ROW_CAP) {
        merge_entry_view *entry = &merge_view.entries[merge_view.entry_count++];
        merge_copy(entry->entry_id, sizeof entry->entry_id, rows_data_text(&inner, place, core_str_from_cstr("id"), digits));
        merge_copy(entry->day, sizeof entry->day, rows_data_text(&inner, place, core_str_from_cstr("day"), digits));
        merge_copy(entry->text, sizeof entry->text, rows_data_text(&inner, place, core_str_from_cstr("text"), digits));
    }
}

static void merge_read_later(const rows_data *outer, rows_place root) {
    rows_data inner;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    if (!rows_data_open(&inner, outer->tail + root.start, root.end - root.start, &merge_later_table)) return;
    while (rows_data_next(&inner, &place) && merge_view.later_count < MERGE_ROW_CAP) {
        merge_later_view *night = &merge_view.later[merge_view.later_count++];
        merge_copy(night->entry_id, sizeof night->entry_id, rows_data_text(&inner, place, core_str_from_cstr("id"), digits));
        merge_copy(night->text, sizeof night->text, rows_data_text(&inner, place, core_str_from_cstr("text"), digits));
        merge_copy(night->day, sizeof night->day, rows_data_text(&inner, place, core_str_from_cstr("day"), digits));
        merge_copy(night->time, sizeof night->time, rows_data_text(&inner, place, core_str_from_cstr("time"), digits));
        merge_copy(night->link, sizeof night->link, rows_data_text(&inner, place, core_str_from_cstr("to"), digits));
    }
}

static void merge_read_after(const rows_data *outer, rows_place root) {
    rows_data inner;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    if (!rows_data_open(&inner, outer->tail + root.start, root.end - root.start, &merge_after_table)) return;
    while (rows_data_next(&inner, &place)) {
        merge_view.after_count += 1u;
        merge_copy(merge_view.after, sizeof merge_view.after, rows_data_text(&inner, place, core_str_from_cstr("text"), digits));
        merge_read_later(&inner, place);
    }
}

static bool merge_open_source(const merge_src_spec *spec, unsigned char *buf, rows_data *out_data) {
    uint32_t bytes = 0;
    rows_reply reply = {.fill = merge_put_upcoming, .subject = spec};
    if (!rows_collect(&reply, buf, MERGE_PLACE_BYTES, &bytes)) return false;
    return rows_data_open(out_data, buf, bytes, &calendar_view_upcoming_table);
}

static bool merge_run(const merge_src_spec *coming, const merge_src_spec *past, int64_t now_utc) {
    rows_data coming_data = {0};
    rows_data past_data = {0};
    rows_data out_data = {0};
    rows_place root = {0};
    char digits[ROWS_DIGITS_BYTES];
    uint32_t out_bytes = 0;
    memset(&merge_view, 0, sizeof merge_view);
    if (!merge_open_source(coming, merge_coming_buf, &coming_data)) return false;
    if (!merge_open_source(past, merge_past_buf, &past_data)) return false;
    month_ask ask = {.coming = &coming_data, .past = &past_data, .now_utc = now_utc,
                     .coming_state = MONTH_READ, .past_state = MONTH_READ};
    if (!month_join(&ask, merge_out_buf, sizeof merge_out_buf, &out_bytes)) return false;
    if (!rows_data_open(&out_data, merge_out_buf, out_bytes, &month_table)) return false;
    while (rows_data_next(&out_data, &root)) {
        merge_copy(merge_view.headline, sizeof merge_view.headline,
                   rows_data_text(&out_data, root, core_str_from_cstr("headline"), digits));
        merge_copy(merge_view.chosen, sizeof merge_view.chosen,
                   rows_data_text(&out_data, root, core_str_from_cstr("chosen"), digits));
        merge_read_entries(&out_data, root);
        merge_read_after(&out_data, root);
    }
    return true;
}

static merge_row_spec merge_make(const char *event, const char *title, const char *iso, const char *state) {
    static char links[MERGE_ROW_CAP][24];
    static uint32_t next;
    uint32_t slot = next % MERGE_ROW_CAP;
    next += 1u;
    core_buf_t buf;
    (void)core_buf_init(&buf, links[slot], sizeof links[slot]);
    core_buf_put_str(&buf, core_str_from_cstr("night:"));
    core_buf_put_str(&buf, core_str_from_cstr(iso));
    return (merge_row_spec){.event = event, .title = title, .start = "22:00", .state = state,
                            .state_words = strcmp(state, "completed") == 0 ? "Over" : "",
                            .link = core_buf_cstr(&buf), .day = merge_day(iso)};
}

static void t_a_running_night_before_a_past_one_is_shown(ctest_t *test) {
    int64_t now = merge_utc("2027-01-16", 19, 20);
    merge_row_spec past_rows[1] = {merge_make("p1", "Past Fifteenth", "2027-01-15", "completed")};
    merge_row_spec coming_rows[1] = {merge_make("c1", "Still Running", "2027-01-14", "open")};
    merge_src_spec coming = {.rows = coming_rows, .count = 1};
    merge_src_spec past = {.rows = past_rows, .count = 1};
    CHECK(test, merge_run(&coming, &past, now));
    CHECK_EQ_U64(test, merge_view.entry_count, 2);
    CHECK_EQ_STR(test, merge_view.entries[0].day, "2027-01-14");
    CHECK_EQ_STR(test, merge_view.entries[0].text, "Still Running");
    CHECK_EQ_STR(test, merge_view.entries[1].day, "2027-01-15");
    CHECK_EQ_STR(test, merge_view.entries[1].text, "Past Fifteenth");
    CHECK_EQ_STR(test, merge_view.headline, "No nights to come");
    CHECK_EQ_STR(test, merge_view.chosen, "2027-01-16");
}

static void t_on_the_same_day_past_stands_before_coming(ctest_t *test) {
    int64_t now = merge_utc("2027-01-16", 19, 20);
    merge_row_spec past_rows[1] = {merge_make("p1", "Earlier Same Day", "2027-01-16", "completed")};
    merge_row_spec coming_rows[1] = {merge_make("c1", "Later Same Day", "2027-01-16", "open")};
    merge_src_spec coming = {.rows = coming_rows, .count = 1};
    merge_src_spec past = {.rows = past_rows, .count = 1};
    CHECK(test, merge_run(&coming, &past, now));
    CHECK_EQ_U64(test, merge_view.entry_count, 2);
    CHECK_EQ_STR(test, merge_view.entries[0].text, "Earlier Same Day");
    CHECK_EQ_STR(test, merge_view.entries[1].text, "Later Same Day");
}

static void t_forty_and_twenty_on_the_same_day_stay_bounded(ctest_t *test) {
    static merge_row_spec coming_rows[40];
    static merge_row_spec past_rows[20];
    static char ids[60][12];
    int64_t now = merge_utc("2027-01-16", 19, 20);
    for (uint32_t index = 0; index < 60; index++) {
        core_buf_t id_buf;
        (void)core_buf_init(&id_buf, ids[index], sizeof ids[index]);
        core_buf_put_str(&id_buf, core_str_from_cstr("sd"));
        core_buf_put_u64(&id_buf, index + 1u);
        merge_row_spec item = merge_make(core_buf_cstr(&id_buf), "Same Day", "2027-01-16", index < 20 ? "completed" : "open");
        if (index < 20) past_rows[index] = item;
        else coming_rows[index - 20u] = item;
    }
    merge_src_spec coming = {.rows = coming_rows, .count = 40};
    merge_src_spec past = {.rows = past_rows, .count = 20};
    CHECK(test, merge_run(&coming, &past, now));
    CHECK_EQ_U64(test, merge_view.entry_count, 60);
    CHECK_EQ_STR(test, merge_view.headline, "1 night to come");
    CHECK_EQ_STR(test, merge_view.entries[0].entry_id, "sd1");
    CHECK_EQ_STR(test, merge_view.entries[19].entry_id, "sd20");
    CHECK_EQ_STR(test, merge_view.entries[20].entry_id, "sd21");
    CHECK_EQ_STR(test, merge_view.entries[59].entry_id, "sd60");
}

static void t_the_nights_after_the_month_stand_below_it(ctest_t *test) {
    int64_t now = merge_utc("2026-12-28", 18, 0);
    merge_row_spec rows[4] = {merge_make("c1", "Cedar Night", "2026-12-30", "open"), merge_make("c2", "Year End", "2026-12-31", "open"),
                              merge_make("c3", "Harbour Sound", "2027-01-01", "open"), merge_make("c4", "Lantern Room", "2027-02-06", "completed")};
    merge_src_spec coming = {.rows = rows, .count = 4};
    merge_src_spec past = {0};
    CHECK(test, merge_run(&coming, &past, now));
    CHECK_EQ_U64(test, merge_view.entry_count, 4);
    CHECK_EQ_U64(test, merge_view.after_count, 1);
    CHECK_EQ_STR(test, merge_view.after, "After December");
    CHECK_EQ_U64(test, merge_view.later_count, 2);
    CHECK_EQ_STR(test, merge_view.later[0].entry_id, "c3");
    CHECK_EQ_STR(test, merge_view.later[0].text, "Harbour Sound");
    CHECK_EQ_STR(test, merge_view.later[0].day, "Fri 1 Jan");
    CHECK_EQ_STR(test, merge_view.later[0].time, "22:00");
    CHECK_EQ_STR(test, merge_view.later[0].link, "night:2027-01-01");
    CHECK_EQ_STR(test, merge_view.later[1].day, "Sat 6 Feb");
}

static void t_the_month_is_that_of_the_chosen_day(ctest_t *test) {
    int64_t now = merge_utc("2026-12-28", 18, 0);
    merge_row_spec rows[2] = {merge_make("c1", "Harbour Sound", "2027-01-02", "open"), merge_make("c2", "Lantern Room", "2027-01-31", "open")};
    merge_src_spec coming = {.rows = rows, .count = 2};
    merge_src_spec past = {0};
    CHECK(test, merge_run(&coming, &past, now));
    CHECK_EQ_STR(test, merge_view.chosen, "2027-01-02");
    CHECK_EQ_U64(test, merge_view.after_count, 0);
    CHECK_EQ_U64(test, merge_view.later_count, 0);
}

CTEST_SUITE("month_merge",
            {"a_running_night_before_a_past_one_is_shown", t_a_running_night_before_a_past_one_is_shown},
            {"on_the_same_day_past_stands_before_coming", t_on_the_same_day_past_stands_before_coming},
            {"forty_and_twenty_on_the_same_day_stay_bounded", t_forty_and_twenty_on_the_same_day_stay_bounded},
            {"the_nights_after_the_month_stand_below_it", t_the_nights_after_the_month_stand_below_it},
            {"the_month_is_that_of_the_chosen_day", t_the_month_is_that_of_the_chosen_day})
