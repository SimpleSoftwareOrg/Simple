#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/face/night/tests/night_kit.h"
#include "ctest/ctest.h"

enum { LIMITS_CYRILLIC_BUF = 400 };

static night_kit_buf limits_cal;
static night_kit_buf limits_shifts;
static night_kit_buf limits_out;
static char limits_text_one[LIMITS_CYRILLIC_BUF];
static char limits_text_two[LIMITS_CYRILLIC_BUF];
static uint32_t limits_total_events;

static const rows_field limits_trouble_cols[1] = {
    {.name = "title", .shape = 2, .key = 14, .kind = ROWS_COLUMN_WORDS},
};
static const rows_table limits_trouble_tbl = {.columns = limits_trouble_cols, .shape = 2, .column_count = 1};

static bool limits_collect(rows_fill_fn fill, const void *subject, night_kit_buf *out) {
    rows_reply reply = {.fill = fill, .subject = subject};
    return rows_collect(&reply, out->place, sizeof out->place, &out->bytes);
}

static bool limits_join_mode(uint64_t *cells_read, bool one_night) {
    rows_data cal_data;
    rows_data shift_data;
    if (!night_kit_open_cal(&limits_cal, &cal_data) || !night_kit_open_shifts(&limits_shifts, &shift_data)) {
        return false;
    }
    night_ask ask = {
        .calendar = &cal_data,
        .shifts = &shift_data,
        .calendar_state = NIGHT_READ,
        .shifts_state = NIGHT_READ,
        .one_night = one_night,
    };
    if (cells_read == NULL) return night_kit_run_join(&ask, &limits_out);
    return night_kit_run_join_counted(&ask, &limits_out, cells_read);
}

static bool limits_join(uint64_t *cells_read) {
    return limits_join_mode(cells_read, true);
}

static size_t limits_fill_cyrillic(char *dest, size_t total) {
    size_t offset = 0;
    if ((total & 1u) != 0) {
        dest[offset] = 'A';
        offset += 1;
    }
    while (offset + 2 <= total) {
        dest[offset] = (char)0xD0;
        dest[offset + 1] = (char)0x94;
        offset += 2;
    }
    dest[offset] = 0;
    return offset;
}

static bool limits_read_first_inner_of(const rows_table *outer_tbl, const rows_table *inner_tbl,
                                       const char *col_name, core_str_t *out) {
    rows_data outer;
    rows_data inner;
    rows_place root = {0};
    rows_place row = {0};
    char digits[ROWS_DIGITS_BYTES];
    if (!rows_data_open(&outer, limits_out.place, limits_out.bytes, outer_tbl)) return false;
    if (!rows_data_next(&outer, &root)) return false;
    if (!rows_data_open(&inner, outer.tail + root.start, root.end - root.start, inner_tbl)) return false;
    if (!rows_data_next(&inner, &row)) return false;
    *out = rows_data_text(&inner, row, core_str_from_cstr(col_name), digits);
    return out->ptr != NULL;
}

static void limits_fill_rest_cal(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("2026-12-04"));
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_NIGHT_DAY, 20791);
    rows_rest(builder, CALENDAR_VIEW_SHAPE_NIGHT_EVENT, 1);
}

static void limits_fill_one_shift(rows *builder, const void *subject) {
    const core_str_t *title = subject;
    rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE);
    rows_text_data(builder, VIEW_SHIFTS_KEY_ROW, core_str_from_cstr("sh-1"));
    rows_text_data(builder, VIEW_SHIFTS_KEY_EVENT, core_str_from_cstr("ev-missing"));
    rows_text_data(builder, VIEW_SHIFTS_KEY_EVENT_TITLE, *title);
    rows_unsigned_data(builder, VIEW_SHIFTS_KEY_NIGHT_DAY, 20791);
}

static void limits_fill_empty(rows *builder, const void *subject) {
    (void)builder;
    (void)subject;
}

static bool limits_ends_cyrillic(core_str_t text, size_t end_offset) {
    if (end_offset < 2 || end_offset > text.len) return false;
    return (unsigned char)text.ptr[end_offset - 2] == 0xD0u && (unsigned char)text.ptr[end_offset - 1] == 0x94u;
}

static void t_a_long_name_stays_whole(ctest_t *test) {
    static const size_t sizes[3] = {383, 384, 385};
    for (uint32_t index = 0; index < 3; index++) {
        size_t body_len = limits_fill_cyrillic(limits_text_one, sizes[index]);
        core_str_t title = {limits_text_one, body_len};
        core_str_t got = {NULL, 0};
        CHECK(test, limits_collect(limits_fill_rest_cal, NULL, &limits_cal));
        CHECK(test, limits_collect(limits_fill_one_shift, &title, &limits_shifts));
        CHECK(test, limits_join(NULL));
        CHECK(test, limits_read_first_inner_of(&night_table, &limits_trouble_tbl, "title", &got));
        CHECK_EQ_MEM(test, got.ptr, got.len, limits_text_one, body_len);
        CHECK(test, limits_ends_cyrillic(got, got.len));
    }
}

static void limits_fill_two_long_titles(rows *builder, const void *subject) {
    (void)subject;
    memset(limits_text_one, 'T', 338);
    limits_text_one[338] = 'A';
    memset(limits_text_two, 'T', 338);
    limits_text_two[338] = 'B';
    rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE);
    rows_text_data(builder, VIEW_SHIFTS_KEY_ROW, core_str_from_cstr("sh-1"));
    rows_text_data(builder, VIEW_SHIFTS_KEY_EVENT, core_str_from_cstr("ev-a"));
    rows_text_data(builder, VIEW_SHIFTS_KEY_EVENT_TITLE, (core_str_t){limits_text_one, 339});
    rows_unsigned_data(builder, VIEW_SHIFTS_KEY_NIGHT_DAY, 20791);
    rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE);
    rows_text_data(builder, VIEW_SHIFTS_KEY_ROW, core_str_from_cstr("sh-2"));
    rows_text_data(builder, VIEW_SHIFTS_KEY_EVENT, core_str_from_cstr("ev-b"));
    rows_text_data(builder, VIEW_SHIFTS_KEY_EVENT_TITLE, (core_str_t){limits_text_two, 339});
    rows_unsigned_data(builder, VIEW_SHIFTS_KEY_NIGHT_DAY, 20791);
}

static void t_rule_five_compares_whole_title(ctest_t *test) {
    const char *json = NULL;
    CHECK(test, limits_collect(limits_fill_rest_cal, NULL, &limits_cal));
    CHECK(test, limits_collect(limits_fill_two_long_titles, NULL, &limits_shifts));
    CHECK(test, limits_join(NULL));
    json = night_kit_to_json(&limits_out);
    CHECK(test, night_kit_json_has(json, "\"id\":\"trouble-1\""));
    CHECK(test, night_kit_json_has(json, "\"id\":\"trouble-2\""));
}

static void t_rule_four_masks_line_break_to_space(ctest_t *test) {
    core_str_t title = core_str_from_cstr("Line1\nLine2\r\tEnd");
    const char *json = NULL;
    CHECK(test, limits_collect(limits_fill_rest_cal, NULL, &limits_cal));
    CHECK(test, limits_collect(limits_fill_one_shift, &title, &limits_shifts));
    CHECK(test, limits_join(NULL));
    json = night_kit_to_json(&limits_out);
    CHECK(test, night_kit_json_has(json, "\"why\":\"elsewhere\",\"title\":\"Line1 Line2  End\""));
}

static void limits_fill_over_variants(rows *builder, const void *subject) {
    (void)subject;
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("2026-12-04"));
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_NIGHT_DAY, 20791);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_EVENT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("ov-zero"));
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_OVER, 0);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_EVENT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("ov-one"));
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_OVER, 1);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_EVENT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("ov-two"));
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_OVER, 2);
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_EVENT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("ov-padded"));
    rows_text_data(builder, CALENDAR_VIEW_KEY_OVER, core_str_from_cstr("01"));
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_EVENT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("ov-word"));
    rows_text_data(builder, CALENDAR_VIEW_KEY_OVER, core_str_from_cstr("yes"));
}

static void t_over_only_for_exact_one(ctest_t *test) {
    const char *json = NULL;
    CHECK(test, limits_collect(limits_fill_over_variants, NULL, &limits_cal));
    CHECK(test, limits_collect(limits_fill_empty, NULL, &limits_shifts));
    CHECK(test, limits_join(NULL));
    json = night_kit_to_json(&limits_out);
    CHECK_EQ_U64(test, night_kit_count(json, "\"what\":\"over\""), 1);
    CHECK(test, night_kit_json_has(json, "\"id\":\"ov-one\",\"title\":null,\"what\":\"over\""));
    CHECK(test, night_kit_json_has(json, "\"id\":\"ov-zero\""));
    CHECK(test, night_kit_json_has(json, "\"id\":\"ov-two\""));
    CHECK(test, night_kit_json_has(json, "\"id\":\"ov-padded\""));
    CHECK(test, night_kit_json_has(json, "\"id\":\"ov-word\""));
}

static void limits_fill_num_edge(rows *builder, const void *subject) {
    uint32_t mode = *(const uint32_t *)subject;
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("2026-12-04"));
    if (mode == 0) {
        rows_unsigned_data(builder, CALENDAR_VIEW_KEY_NIGHT_DAY, 9223372036854775807ULL);
        rows_signed_data(builder, CALENDAR_VIEW_KEY_COUNT, -INT64_MAX);
    } else if (mode == 1) {
        rows_unsigned_data(builder, CALENDAR_VIEW_KEY_NIGHT_DAY, 9223372036854775808ULL);
        rows_text_data(builder, CALENDAR_VIEW_KEY_COUNT, core_str_from_cstr("-9223372036854775809"));
    } else {
        rows_text_data(builder, CALENDAR_VIEW_KEY_NIGHT_DAY, core_str_from_cstr("-9223372036854775809"));
        rows_unsigned_data(builder, CALENDAR_VIEW_KEY_COUNT, 9223372036854775808ULL);
    }
}

static bool limits_read_root_cell(const char *col_name, core_str_t *out, char digits[ROWS_DIGITS_BYTES]) {
    rows_data outer;
    rows_place root = {0};
    if (!rows_data_open(&outer, limits_out.place, limits_out.bytes, &night_table)) return false;
    if (!rows_data_next(&outer, &root)) return false;
    *out = rows_data_text(&outer, root, core_str_from_cstr(col_name), digits);
    return out->ptr != NULL;
}

static bool limits_omits_night_and_count(uint32_t mode) {
    const char *json = NULL;
    if (!limits_collect(limits_fill_num_edge, &mode, &limits_cal)) return false;
    if (!limits_join(NULL)) return false;
    json = night_kit_to_json(&limits_out);
    return night_kit_json_has(json, "\"night_day\":null,\"events_count\":null");
}

static void t_night_and_count_overflow_checks(ctest_t *test) {
    uint32_t mode = 0;
    char digits[ROWS_DIGITS_BYTES];
    core_str_t got = {NULL, 0};
    CHECK(test, limits_collect(limits_fill_empty, NULL, &limits_shifts));
    CHECK(test, limits_collect(limits_fill_num_edge, &mode, &limits_cal));
    CHECK(test, limits_join(NULL));
    CHECK(test, limits_read_root_cell("night_day", &got, digits));
    CHECK_EQ_MEM(test, got.ptr, got.len, "9223372036854775807", 19);
    CHECK(test, limits_read_root_cell("events_count", &got, digits));
    CHECK_EQ_MEM(test, got.ptr, got.len, "-9223372036854775807", 20);
    CHECK(test, limits_omits_night_and_count(1));
    CHECK(test, limits_omits_night_and_count(2));
}

static void limits_fill_many_events(rows *builder, const void *subject) {
    uint32_t max_rows = *(const uint32_t *)subject;
    char single[2] = {0, 0};
    limits_total_events = 0;
    rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT);
    rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr("2026-12-04"));
    rows_unsigned_data(builder, CALENDAR_VIEW_KEY_NIGHT_DAY, 20791);
    for (uint32_t index = 0; index < max_rows; index++) {
        rows mark = *builder;
        single[0] = index < 40 ? (char)('!' + index) : 'z';
        rows_begin(builder, CALENDAR_VIEW_SHAPE_NIGHT_EVENT);
        rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, (core_str_t){single, 1});
        if (builder->overflow) {
            rows_restore(builder, &mark);
            break;
        }
        limits_total_events += 1;
    }
}

static void limits_fill_many_shifts(rows *builder, const void *subject) {
    uint32_t max_rows = *(const uint32_t *)subject;
    char single[2] = {0, 0};
    for (uint32_t index = 0; index < max_rows; index++) {
        rows mark = *builder;
        single[0] = index < 40 ? (char)('!' + index) : 'z';
        rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE);
        rows_text_data(builder, VIEW_SHIFTS_KEY_ROW, (core_str_t){single, 1});
        rows_text_data(builder, VIEW_SHIFTS_KEY_EVENT, core_str_from_cstr("m"));
        rows_text_data(builder, VIEW_SHIFTS_KEY_EVENT_TITLE,
                       core_str_from_cstr(index < 40 ? "x" : "y"));
        rows_unsigned_data(builder, VIEW_SHIFTS_KEY_NIGHT_DAY, 20791);
        if (builder->overflow) {
            rows_restore(builder, &mark);
            break;
        }
    }
}

static bool limits_check_bounded_sizes(void) {
    return limits_total_events > 40 && limits_cal.bytes <= 65488 && limits_cal.bytes >= 65472 &&
           limits_shifts.bytes <= 65488 && limits_shifts.bytes >= 65456;
}

static bool limits_check_bounded_json(void) {
    const char *json = night_kit_to_json(&limits_out);
    if (!night_kit_json_has(json, "\"id\":\"!\"") || !night_kit_json_has(json, "\"id\":\"H\"")) return false;
    if (night_kit_json_has(json, "\"id\":\"z\"")) return false;
    return night_kit_json_has(json, "\"title\":\"x\"") &&
           !night_kit_json_has(json, "\"title\":\"y\"");
}

static void t_bounded_work_on_65488_byte_events_and_shifts(ctest_t *test) {
    uint32_t max_rows = 10000;
    uint64_t cells_read = 0;
    rows_data out_data;
    rows_place root = {0};
    CHECK(test, limits_collect(limits_fill_many_events, &max_rows, &limits_cal));
    CHECK(test, limits_collect(limits_fill_many_shifts, &max_rows, &limits_shifts));
    CHECK(test, limits_check_bounded_sizes());
    CHECK(test, limits_join(&cells_read));
    CHECK(test, cells_read < 12000);
    CHECK(test, rows_data_open(&out_data, limits_out.place, limits_out.bytes, &night_table));
    CHECK(test, rows_data_next(&out_data, &root));
    CHECK_EQ_U64(test, rows_data_rest(&out_data, root, 5), limits_total_events - 40);
    CHECK(test, limits_check_bounded_json());
}

CTEST_SUITE("night_limits",
            {"a_long_name_stays_whole", t_a_long_name_stays_whole},
            {"rule_five_compares_whole_title", t_rule_five_compares_whole_title},
            {"rule_four_masks_line_break", t_rule_four_masks_line_break_to_space},
            {"over_only_for_exact_one", t_over_only_for_exact_one},
            {"night_and_count_overflow_checks", t_night_and_count_overflow_checks},
            {"bounded_work_65488_events_shifts", t_bounded_work_on_65488_byte_events_and_shifts})
