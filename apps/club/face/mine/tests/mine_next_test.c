#include "apps/club/face/mine/mine.h"

#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jw/jw.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

enum { MINE_NEXT_TEST_BYTES = 65536, MINE_NEXT_TEST_WORDS = 1024 };

typedef struct mine_next_test_shift {
    const char *number;
    const char *day;
    const char *day_words;
    const char *time_words;
    const char *position;
    const char *title;
    const char *link;
    const char *note;
} mine_next_test_shift;

typedef struct mine_next_test_spec {
    const mine_next_test_shift *shifts;
    uint32_t count;
    uint32_t reserved;
    int64_t now_utc;
} mine_next_test_spec;

static unsigned char mine_next_test_src[MINE_NEXT_TEST_BYTES];
static unsigned char mine_next_test_out[MINE_NEXT_TEST_BYTES];
static char mine_next_test_json[MINE_NEXT_TEST_BYTES];
static char mine_next_test_words[MINE_NEXT_TEST_WORDS];
static uint32_t mine_next_test_out_bytes;

static int64_t mine_next_test_now(const char *day, int32_t hour, int32_t minute) {
    int32_t number = 0;
    if (!eutime_day_from_text(core_str_from_cstr(day), &number)) return 0;
    return eutime_local_to_utc(number, hour * 3600 + minute * 60, VENUE_CALENDAR_UTC_OFFSET_S);
}

static void mine_next_test_put_shift(rows *builder, const mine_next_test_shift *shift) {
    int32_t day = 0;
    rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE);
    rows_text_data(builder, VIEW_SHIFTS_KEY_ROW, core_str_from_cstr(shift->number));
    rows_text_data(builder, VIEW_SHIFTS_KEY_DAY_WORDS, core_str_from_cstr(shift->day_words));
    rows_text_data(builder, VIEW_SHIFTS_KEY_TIME_WORDS, core_str_from_cstr(shift->time_words));
    rows_text_data(builder, VIEW_SHIFTS_KEY_POSITION, core_str_from_cstr(shift->position));
    rows_text_data(builder, VIEW_SHIFTS_KEY_TITLE, core_str_from_cstr(shift->title));
    if (shift->day != NULL && eutime_day_from_text(core_str_from_cstr(shift->day), &day) && day >= 0) {
        rows_unsigned_data(builder, VIEW_SHIFTS_KEY_NIGHT, (uint64_t)day);
    }
    if (shift->link != NULL) rows_text_data(builder, VIEW_SHIFTS_KEY_TO, core_str_from_cstr(shift->link));
    if (shift->note != NULL) {
        rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE_NOTE);
        rows_text_data(builder, VIEW_SHIFTS_KEY_NOTE_TEXT, core_str_from_cstr(shift->note));
    }
}

static void mine_next_test_fill_src(rows *builder, const void *subject) {
    const mine_next_test_spec *spec = subject;
    for (uint32_t index = 0u; index < spec->count; index++) {
        mine_next_test_put_shift(builder, &spec->shifts[index]);
    }
}

typedef struct mine_next_test_join_arg {
    const rows_data *data;
    int64_t now_utc;
} mine_next_test_join_arg;

static void mine_next_test_join(rows *builder, const void *subject) {
    const mine_next_test_join_arg *arg = subject;
    mine_next_fill(builder, arg->data, arg->now_utc);
}

static core_str_t mine_next_test_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static const char *mine_next_test_write_json(void) {
    rows_data data;
    rows_place place = {0};
    rows_words words = {.place = mine_next_test_words, .capacity = sizeof mine_next_test_words,
                        .shown = mine_next_test_shown, .broken = core_str_from_cstr("?")};
    core_buf_t out;
    json_writer_t writer;
    memset(mine_next_test_json, 0, sizeof mine_next_test_json);
    if (!rows_data_open(&data, mine_next_test_out, mine_next_test_out_bytes, &mine_next_table)) return "bad open";
    if (!core_buf_init(&out, mine_next_test_json, sizeof mine_next_test_json - 1u) || !json_w_init(&writer, &out)) return "bad buf";
    json_w_begin_array(&writer);
    while (rows_data_next(&data, &place)) (void)rows_data_write(&data, place, &words, &writer);
    json_w_end_array(&writer);
    return json_w_ok(&writer) ? mine_next_test_json : "bad json";
}

static const char *mine_next_test_run(const mine_next_test_spec *spec) {
    rows_data source;
    uint32_t src_bytes = 0u;
    rows_reply src_reply = {.fill = mine_next_test_fill_src, .subject = spec};
    mine_next_test_join_arg arg = {.data = &source, .now_utc = spec->now_utc};
    rows_reply out_reply = {.fill = mine_next_test_join, .subject = &arg};
    if (!rows_collect(&src_reply, mine_next_test_src, sizeof mine_next_test_src, &src_bytes)) return "bad src";
    if (!rows_data_open(&source, mine_next_test_src, src_bytes, &view_shifts_mine_table)) return "bad read";
    if (!rows_collect(&out_reply, mine_next_test_out, sizeof mine_next_test_out, &mine_next_test_out_bytes)) return "bad out";
    return mine_next_test_write_json();
}

static void t_next_table_is_sound_and_every_row_has_its_number(ctest_t *test) {
    CHECK(test, rows_table_sound(&mine_next_table) && rows_table_told(&mine_next_table));
    CHECK(test, rows_table_ids(&mine_next_table, 2) && rows_table_ids(&mine_next_table, 4));
}

static void t_the_next_shift_is_the_one_after_tonight(ctest_t *test) {
    static const mine_next_test_shift shifts[3] = {
        {"s1", "2027-01-16", "Tonight", "22:00 to 04:00", "Bar", "Velvet Saturday", "night:2027-01-16", NULL},
        {"s2", "2027-01-21", "Thu 21 Jan", "21:30 to 03:00", "Door", "Paper Lanterns", "night:2027-01-21", NULL},
        {"s3", "2027-01-22", "Fri 22 Jan", "22:00 to 05:00", "Bar", "Glass Harbour", "night:2027-01-22", NULL},
    };
    const mine_next_test_spec spec = {.shifts = shifts, .count = 3u, .now_utc = mine_next_test_now("2027-01-16", 19, 20)};
    const char *json = mine_next_test_run(&spec);
    CHECK(test, strstr(json, "\"id\":\"s2\"") != NULL);
    CHECK(test, strstr(json, "Door") != NULL && strstr(json, "21:30 to 03:00") != NULL);
    CHECK(test, strstr(json, "Paper Lanterns") != NULL && strstr(json, "night:2027-01-21") != NULL);
    CHECK(test, strstr(json, "s1") == NULL && strstr(json, "s3") == NULL);
}

static void t_only_tonight_gives_no_next_shift(ctest_t *test) {
    static const mine_next_test_shift shifts[1] = {
        {"s1", "2027-01-16", "Tonight", "22:00 to 04:00", "Bar", "Velvet Saturday", "night:2027-01-16", NULL},
    };
    const mine_next_test_spec spec = {.shifts = shifts, .count = 1u, .now_utc = mine_next_test_now("2027-01-16", 19, 20)};
    CHECK_EQ_STR(test, mine_next_test_run(&spec), "[]");
}

static void t_cancelled_and_removed_follow_mine_rules(ctest_t *test) {
    static const mine_next_test_shift cancelled[1] = {
        {"s2", "2027-01-21", "Thu 21 Jan", "21:30 to 03:00", "Door", "Paper Lanterns (cancelled)",
         "night:2027-01-21", "This event is cancelled."},
    };
    static const mine_next_test_shift removed[1] = {
        {"s2", "2027-01-21", "Thu 21 Jan", "no times", "Door", "(removed)",
         NULL, "This event is no longer in the calendar. Ask who plans the shifts."},
    };
    const int64_t now_utc = mine_next_test_now("2027-01-16", 19, 20);
    const char *json = mine_next_test_run(&(mine_next_test_spec){.shifts = cancelled, .count = 1u, .now_utc = now_utc});
    CHECK(test, strstr(json, "Paper Lanterns (cancelled)") != NULL && strstr(json, "This event is cancelled.") != NULL);
    CHECK(test, strstr(json, "night:2027-01-21") != NULL && strstr(json, "\"gone\":[]") != NULL);
    json = mine_next_test_run(&(mine_next_test_spec){.shifts = removed, .count = 1u, .now_utc = now_utc});
    CHECK(test, strstr(json, "\"open\":[]") != NULL && strstr(json, "\"gone\":[{\"id\":\"s2\"") != NULL);
    CHECK(test, strstr(json, "This event is no longer in the calendar. Ask who plans the shifts.") != NULL);
}

static void t_unordered_shifts_pick_earliest_after_tonight(ctest_t *test) {
    static const mine_next_test_shift shifts[3] = {
        {"s3", "2027-01-22", "Fri 22 Jan", "22:00 to 05:00", "Bar", "Glass Harbour", "night:2027-01-22", NULL},
        {"s0", NULL, "No day", "no times", "Bar", "(removed)", NULL, NULL},
        {"s2", "2027-01-21", "Thu 21 Jan", "21:30 to 03:00", "Door", "Paper Lanterns", "night:2027-01-21", NULL},
    };
    const mine_next_test_spec spec = {.shifts = shifts, .count = 3u, .now_utc = mine_next_test_now("2027-01-16", 19, 20)};
    const char *json = mine_next_test_run(&spec);
    CHECK(test, strstr(json, "\"id\":\"s2\"") != NULL && strstr(json, "s3") == NULL && strstr(json, "s0") == NULL);
}

CTEST_SUITE("mine_next",
            {"next_table_is_sound_and_every_row_has_its_number", t_next_table_is_sound_and_every_row_has_its_number},
            {"the_next_shift_is_the_one_after_tonight", t_the_next_shift_is_the_one_after_tonight},
            {"only_tonight_gives_no_next_shift", t_only_tonight_gives_no_next_shift},
            {"cancelled_and_removed_follow_mine_rules", t_cancelled_and_removed_follow_mine_rules},
            {"unordered_shifts_pick_earliest_after_tonight", t_unordered_shifts_pick_earliest_after_tonight})
