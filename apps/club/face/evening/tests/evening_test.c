#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/face/evening/evening.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

enum { TEST_BUF_BYTES = 16384, TEST_JSON_BYTES = 32768 };

static unsigned char test_cal_bytes[TEST_BUF_BYTES];
static uint32_t test_cal_len;
static unsigned char test_shift_bytes[TEST_BUF_BYTES];
static uint32_t test_shift_len;
static unsigned char test_out_bytes[TEST_BUF_BYTES];
static uint32_t test_out_len;
static char test_json[TEST_JSON_BYTES];

typedef struct test_event_spec {
    const char *row_id;
    const char *title;
    const char *time_words;
    const char *state;
    const char *state_words;
    const char *line_up;
    const char *dress;
    const char *beginning;
    const char *ticket_name;
    const char *ticket_price;
    bool over;
    uint8_t reserved[7];
} test_event_spec;

static const rows_field test_cal_root_cols[] = {
    {.name = "id", .shape = CALENDAR_VIEW_SHAPE_NIGHT, .key = CALENDAR_VIEW_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY},
};
static const rows_table test_cal_root_table = {.columns = test_cal_root_cols, .shape = CALENDAR_VIEW_SHAPE_NIGHT, .column_count = 1};
static const rows_field test_shift_cols[] = {
    {.name = "id", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_ROW, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "event", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_EVENT, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "work_words", .shape = VIEW_SHIFTS_SHAPE_MINE, .key = VIEW_SHIFTS_KEY_WORK_WORDS, .kind = ROWS_COLUMN_WORDS},
};
static const rows_table test_shift_table = {.columns = test_shift_cols, .shape = VIEW_SHIFTS_SHAPE_MINE, .column_count = 3};

static void evening_test_put_opt(rows *builder, uint8_t key, const char *text) {
    if (text != NULL) rows_text_data(builder, key, core_str_from_cstr(text));
}

static void evening_test_put_event(rows *builder, const test_event_spec *spec) {
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_EVENT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr(spec->row_id));
    evening_test_put_opt(builder, CALENDAR_VIEW_KEY_TITLE, spec->title);
    evening_test_put_opt(builder, CALENDAR_VIEW_KEY_SPAN, spec->time_words);
    evening_test_put_opt(builder, CALENDAR_VIEW_KEY_STATE, spec->state);
    evening_test_put_opt(builder, CALENDAR_VIEW_KEY_STATE_WORDS, spec->state_words);
    evening_test_put_opt(builder, CALENDAR_VIEW_KEY_LINE_UP, spec->line_up);
    evening_test_put_opt(builder, CALENDAR_VIEW_KEY_DRESS, spec->dress);
    evening_test_put_opt(builder, CALENDAR_VIEW_KEY_BEGINNING, spec->beginning);
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_OVER, spec->over ? 1u : 0u);
    if (spec->ticket_name == NULL && spec->ticket_price == NULL) return;
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_TICKET);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("t1"));
    evening_test_put_opt(builder, CALENDAR_VIEW_KEY_NAME, spec->ticket_name);
    evening_test_put_opt(builder, CALENDAR_VIEW_KEY_PRICE_WORDS, spec->ticket_price);
}

typedef struct test_cal_list {
    const test_event_spec *events;
    size_t count;
} test_cal_list;

static void evening_test_fill_cal(rows *builder, const void *subject) {
    const test_cal_list *list = subject;
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("2027-01-16"));
    for (size_t index = 0; index < list->count; index++) evening_test_put_event(builder, &list->events[index]);
}

static void evening_test_fill_shift(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE);
    rows_text_data(builder, VIEW_SHIFTS_KEY_ROW, core_str_from_cstr("s1"));
    rows_text_data(builder, VIEW_SHIFTS_KEY_EVENT, core_str_from_cstr("ev1"));
    rows_text_data(builder, VIEW_SHIFTS_KEY_WORK_WORDS, core_str_from_cstr("You work: Bar, 20:30 to 02:30"));
    rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE_NOTE);
    rows_text_data(builder, VIEW_SHIFTS_KEY_NOTE_TEXT, core_str_from_cstr("Help set up the back counter."));
}

static void evening_test_fill_out(rows *builder, const void *subject) {
    const evening_events_ask *ask = subject;
    rows_begin(builder, EVENING_SHAPE_NIGHT);
    rows_text_data(builder, EVENING_KEY_ROW, core_str_from_cstr("night"));
    evening_emit_events(builder, ask);
}

static char test_clean[TEST_BUF_BYTES];

static core_str_t evening_test_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static const char *evening_test_write(void) {
    static rows_data out_data;
    static core_buf_t out_buf;
    static json_writer_t writer;
    rows_words words = {.place = test_clean, .capacity = sizeof test_clean, .shown = evening_test_shown,
                        .broken = core_str_from_cstr("?")};
    rows_place out_root = {0};
    if (!rows_data_open(&out_data, test_out_bytes, test_out_len, &evening_plan_table) || !rows_data_next(&out_data, &out_root)) return "";
    if (!core_buf_init(&out_buf, test_json, sizeof test_json - 1u) || !json_w_init(&writer, &out_buf)) return "";
    if (!rows_data_write(&out_data, out_root, &words, &writer) || !json_w_ok(&writer)) return "";
    test_json[core_buf_str(&out_buf).len] = '\0';
    return test_json;
}

typedef struct test_run_ask {
    const test_event_spec *events;
    size_t count;
    int32_t shown;
    int32_t today;
    bool with_shift;
    uint8_t reserved[7];
} test_run_ask;

static const char *evening_test_run(const test_run_ask *spec) {
    static rows_data cal_data;
    static rows_data shift_data;
    test_cal_list list = {.events = spec->events, .count = spec->count};
    rows_reply cal_reply = {.fill = evening_test_fill_cal, .subject = &list};
    rows_reply shift_reply = {.fill = evening_test_fill_shift};
    rows_place root = {0};
    if (!rows_collect(&cal_reply, test_cal_bytes, sizeof test_cal_bytes, &test_cal_len)) return "";
    if (!rows_data_open(&cal_data, test_cal_bytes, test_cal_len, &test_cal_root_table) || !rows_data_next(&cal_data, &root)) return "";
    if (spec->with_shift && (!rows_collect(&shift_reply, test_shift_bytes, sizeof test_shift_bytes, &test_shift_len) ||
                             !rows_data_open(&shift_data, test_shift_bytes, test_shift_len, &test_shift_table))) {
        return "";
    }
    evening_events_ask ask = {.cal_data = &cal_data, .shift_data = spec->with_shift ? &shift_data : NULL, .cal_root = root,
                              .event_first_bits = UINT64_MAX, .shift_here_bits = spec->with_shift ? 1u : 0u,
                              .shown_night = spec->shown, .today = spec->today, .has_night = true, .has_today = true,
                              .has_shifts = spec->with_shift};
    rows_reply out_reply = {.fill = evening_test_fill_out, .subject = &ask};
    return rows_collect(&out_reply, test_out_bytes, sizeof test_out_bytes, &test_out_len) ? evening_test_write() : "";
}

static void evening_test_t_table_is_sound(ctest_t *test) {
    CHECK(test, rows_table_sound(&evening_plan_table));
    CHECK(test, rows_table_told(&evening_plan_table));
    CHECK_EQ_U64(test, evening_plan_table.column_count, 31);
    CHECK_EQ_U64(test, evening_plan_table.list_count, 15);
    CHECK(test, rows_table_list(&evening_plan_table, EVENING_SHAPE_NIGHT, core_str_from_cstr("sides")) == NULL);
    CHECK(test, rows_table_list(&evening_plan_table, EVENING_SHAPE_EVENT, core_str_from_cstr("miss")) == NULL);
}

static void evening_test_check_unknown_absent(ctest_t *test, const char *json) {
    CHECK(test, strstr(json, "Not in the calendar yet") == NULL);
    CHECK(test, strstr(json, "Not said") == NULL);
    CHECK(test, strstr(json, "No text yet") == NULL);
}

static void evening_test_t_cards_and_heads(ctest_t *test) {
    static const test_event_spec events[2] = {
        {"ev1", "Velvet Saturday", "21:30 to 01:30", "open", NULL, "DJ Mira Sol", "no sportswear", "Two rooms open.", "Regular", "15.00 EUR", false, {0}},
        {"ev2", "Late Room", "00:00 to 04:00", "open", NULL, "Not in the calendar yet", "Not said", "No text yet", NULL, NULL, true, {0}},
    };
    const test_run_ask spec = {.events = events, .count = 2, .shown = 20834, .today = 20834, .with_shift = true};
    const char *json = evening_test_run(&spec);
    CHECK(test, strstr(json, "\"time_words\":\"Saturday 16 January, 21:30 to 01:30\"") != NULL);
    CHECK(test, strstr(json, "Velvet Saturday") == NULL);
    CHECK(test, strstr(json, "\"title\":\"Late Room\",\"time_words\":\"00:00 to 04:00, over\"") != NULL);
    CHECK(test, strstr(json, "\"work\":[{\"heading\":\"You work\",\"text\":\"Bar, 20:30 to 02:30\\u000aHelp set up the back counter.\"}]") != NULL);
    CHECK(test, strstr(json, "\"line_up\":[{\"text\":\"DJ Mira Sol\"}]") != NULL);
    CHECK(test, strstr(json, "\"door\":[{\"text\":\"Regular, 15.00 EUR\\u000aDress: no sportswear\"}]") != NULL);
    CHECK(test, strstr(json, "\"about\":[{\"text\":\"Two rooms open.\"}]") != NULL);
    CHECK(test, strstr(json, "\"head_first\":[],\"head_more\":[{\"title\":\"Late Room\"") != NULL);
    evening_test_check_unknown_absent(test, json);
}

static void evening_test_t_year_and_dress_alone(ctest_t *test) {
    static const test_event_spec event = {"ev1", "Future", "21:00 to 02:00", "cancelled", "Cancelled",
                                          "Not in the calendar yet", "dark coat", "No text yet", NULL, NULL, true, {0}};
    const test_run_ask spec = {.events = &event, .count = 1, .shown = 21199, .today = 20834, .with_shift = false};
    const char *json = evening_test_run(&spec);
    CHECK(test, strstr(json, "\"time_words\":\"Sunday 16 January 2028, 21:00 to 02:00\"") != NULL);
    CHECK(test, strstr(json, "\"state_rows\":[{\"text\":\"Cancelled\"}]") != NULL);
    CHECK(test, strstr(json, "\"work\":[]") != NULL && strstr(json, "\"line_up\":[]") != NULL && strstr(json, "\"about\":[]") != NULL);
    CHECK(test, strstr(json, "\"door\":[{\"text\":\"Dress: dark coat\"}]") != NULL);
}

static void evening_test_t_a_line_stands_whole_or_not_at_all(ctest_t *test) {
    static char longest[EVENING_JOINED_BYTES];
    memset(longest, 'x', sizeof longest - 1u);
    for (size_t bytes = EVENING_JOINED_BYTES - 32u; bytes < EVENING_JOINED_BYTES; bytes++) {
        const test_event_spec event = {"ev1", "Quiet", "21:00 to 02:00", "open", NULL, "Not in the calendar yet", "dark coat", "No text yet",
                                       longest + (sizeof longest - 1u - bytes), "15.00 EUR", false, {0}};
        const test_run_ask spec = {.events = &event, .count = 1, .shown = 20834, .today = 20834, .with_shift = false};
        const char *json = evening_test_run(&spec);
        CHECK(test, (strstr(json, "xxx") != NULL) == (strstr(json, "x, 15.00 EUR") != NULL));
        CHECK(test, (strstr(json, "Dress: ") != NULL) == (strstr(json, "Dress: dark coat\"}]") != NULL));
        CHECK(test, strstr(json, "xxx") != NULL || strstr(json, "Dress: dark coat") != NULL);
    }
}

static void evening_test_t_empty_event_has_no_cards(ctest_t *test) {
    static const test_event_spec event = {"ev1", "Quiet", "21:00 to 02:00", "open", NULL,
                                          "Not in the calendar yet", "Not said", "No text yet", NULL, NULL, false, {0}};
    const test_run_ask spec = {.events = &event, .count = 1, .shown = 20834, .today = 20834, .with_shift = false};
    const char *json = evening_test_run(&spec);
    CHECK(test, strstr(json, "\"work\":[]") != NULL && strstr(json, "\"line_up\":[]") != NULL);
    CHECK(test, strstr(json, "\"door\":[]") != NULL && strstr(json, "\"about\":[]") != NULL);
}

CTEST_SUITE("evening",
            {"table_is_sound", evening_test_t_table_is_sound},
            {"cards_and_heads", evening_test_t_cards_and_heads},
            {"year_and_dress_alone", evening_test_t_year_and_dress_alone},
            {"a_line_stands_whole_or_not_at_all", evening_test_t_a_line_stands_whole_or_not_at_all},
            {"empty_event_has_no_cards", evening_test_t_empty_event_has_no_cards})
