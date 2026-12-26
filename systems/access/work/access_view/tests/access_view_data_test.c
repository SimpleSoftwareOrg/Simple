#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/access/work/access_view/tests/access_view_bench.h"

static char g_data_ids[512];

static bool check_table_sound(const rows_table *table) {
    return table != NULL && rows_table_sound(table) && rows_table_told(table) && rows_table_ids(table, table->shape);
}

static bool data_has_bytes(const unsigned char *tail, uint32_t bytes, const char *needle) {
    size_t len = strlen(needle);
    if (len == 0u || bytes < len) return false;
    for (uint32_t offset = 0; offset <= bytes - (uint32_t)len; offset++) {
        if (memcmp(tail + offset, needle, len) == 0) return true;
    }
    return false;
}

static bool check_data_clean(uint16_t tool, uint32_t person, uint64_t after, uint32_t *rows_out) {
    const rows_table *table = access_view_table_of(tool);
    call_reply fixed;
    uint32_t tail_bytes = 0;
    const unsigned char *tail;
    rows_data data;
    rows_place found = {0};
    access_view_bench_ask_data(tool, person, CALL_CALLER_PERSON, after);
    if (!access_view_bench_reply_fixed(&fixed) || fixed.overflow != 0u || fixed.is_error != 0u) return false;
    tail = access_view_bench_tail(&tail_bytes);
    if (tail == NULL || !rows_data_open(&data, tail, tail_bytes, table)) return false;
    if (rows_data_unnamed(&data, &found) || rows_data_idless(&data, &found)) return false;
    *rows_out = fixed.rows;
    return true;
}

static bool data_ids_are(uint16_t tool, const char *expected) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = access_view_bench_tail(&tail_bytes);
    const rows_table *table = access_view_table_of(tool);
    rows_data data;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    size_t used = 0;
    if (tail == NULL || !rows_data_open(&data, tail, tail_bytes, table)) return false;
    while (rows_data_next(&data, &place)) {
        core_str_t value = rows_data_text(&data, place, core_str_from_cstr("id"), digits);
        if (used > 0u && used < sizeof g_data_ids) g_data_ids[used++] = ',';
        if (used + value.len > sizeof g_data_ids) return false;
        memcpy(g_data_ids + used, value.ptr, value.len);
        used += value.len;
    }
    return core_str_eq((core_str_t){g_data_ids, used}, core_str_from_cstr(expected));
}

static bool data_field_is(uint16_t tool, const char *row_id, const char *field, const char *expected) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = access_view_bench_tail(&tail_bytes);
    const rows_table *table = access_view_table_of(tool);
    rows_data data;
    rows_place place = {0};
    char id_digits[ROWS_DIGITS_BYTES];
    char val_digits[ROWS_DIGITS_BYTES];
    if (tail == NULL || !rows_data_open(&data, tail, tail_bytes, table)) return false;
    while (rows_data_next(&data, &place)) {
        core_str_t found = rows_data_text(&data, place, core_str_from_cstr("id"), id_digits);
        if (!core_str_eq(found, core_str_from_cstr(row_id))) continue;
        core_str_t value = rows_data_text(&data, place, core_str_from_cstr(field), val_digits);
        return core_str_eq(value, core_str_from_cstr(expected));
    }
    return false;
}

static bool data_no_secret(void) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = access_view_bench_tail(&tail_bytes);
    return tail != NULL && !data_has_bytes(tail, tail_bytes, "SECRET_NAME");
}

static uint64_t data_rest_for(uint16_t tool) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = access_view_bench_tail(&tail_bytes);
    const rows_table *table = access_view_table_of(tool);
    rows_data data;
    if (tail == NULL || !rows_data_open(&data, tail, tail_bytes, table)) return UINT64_MAX;
    return rows_data_rest(&data, (rows_place){0, tail_bytes}, table->shape);
}

static uint32_t count_top_rows(uint16_t tool) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = access_view_bench_tail(&tail_bytes);
    const rows_table *table = access_view_table_of(tool);
    rows_data data;
    rows_place place = {0};
    uint32_t count = 0;
    if (tail == NULL || !rows_data_open(&data, tail, tail_bytes, table)) return UINT32_MAX;
    while (rows_data_next(&data, &place)) count++;
    return count;
}

static void check_owner_data(ctest_t *test) {
    static const uint16_t tools[8] = {0, 1, 2, 9, 11, 13, 15, 16};
    static const char *const ids[8] = {"1,2,3,4,5,70", "70,80", "4", "10,11", "9", "500,502,503", "3,4,5", "1,2"};
    static const uint32_t counts[8] = {9, 5, 1, 2, 1, 3, 4, 2};
    uint32_t rows_got = 0;
    for (uint32_t index = 0; index < 8u; index++) {
        CHECK(test, check_data_clean(tools[index], 1, 0, &rows_got));
        CHECK_EQ_U64(test, rows_got, counts[index]);
        CHECK(test, data_ids_are(tools[index], ids[index]));
        if (tools[index] == ACCESS_TOOL_PEOPLE_LIST) {
            CHECK(test, data_field_is(tools[index], "1", "role", "owner"));
            CHECK(test, data_field_is(tools[index], "2", "role", "member"));
        }
        if (tools[index] == ACCESS_TOOL_KEYS_LIST) {
            CHECK(test, data_field_is(tools[index], "5", "name", "name sealed"));
            CHECK(test, data_no_secret());
        }
    }
}

static void check_member_data(ctest_t *test) {
    static const uint16_t tools[8] = {0, 1, 2, 9, 11, 13, 15, 16};
    static const char *const ids[8] = {"2", "70", "", "", "", "500,502", "", ""};
    static const uint32_t counts[8] = {2, 2, 0, 0, 0, 2, 0, 0};
    uint32_t rows_got = 0;
    for (uint32_t index = 0; index < 8u; index++) {
        CHECK(test, check_data_clean(tools[index], 2, 0, &rows_got));
        CHECK_EQ_U64(test, rows_got, counts[index]);
        CHECK(test, data_ids_are(tools[index], ids[index]));
    }
}

static void t_every_table_is_sound_and_told(ctest_t *test) {
    static const uint16_t tools[8] = {0, 1, 2, 9, 11, 13, 15, 16};
    for (uint32_t index = 0; index < 8u; index++) {
        CHECK(test, check_table_sound(access_view_table_of(tools[index])));
    }
    CHECK(test, access_view_table_of(3) == NULL);
    CHECK(test, access_view_table_of(99) == NULL);
}

static void t_rows_for_screens_are_the_same_rows(ctest_t *test) {
    uint32_t rows_got = 0;
    access_view_bench_load_fixture();
    access_view_bench_get_world()->sessions.rows[2] = (passkeys_session){
        .until_us = ACCESS_VIEW_BENCH_T0, .session = 12, .person = 1, .key = 10, .kind = PASSKEYS_BROWSER};
    access_view_bench_get_world()->sessions.count = 3;
    check_owner_data(test);
    check_member_data(test);
    access_view_bench_get_world()->members.count = 41;
    for (uint32_t index = 0; index < 41u; index++) {
        access_view_bench_get_world()->members.rows[index].person = index + 1u;
        access_view_bench_get_world()->members.rows[index].owner = index == 0u ? 1u : 0u;
    }
    CHECK(test, check_data_clean(ACCESS_TOOL_PEOPLE_LIST, 1, 0, &rows_got));
    CHECK_EQ_U64(test, rows_got, 44u);
    CHECK_EQ_U64(test, count_top_rows(ACCESS_TOOL_PEOPLE_LIST), 40u);
    CHECK_EQ_U64(test, data_rest_for(ACCESS_TOOL_PEOPLE_LIST), 1u);
}

static void t_long_acts_stop_while_the_bytes_fit(ctest_t *test) {
    call_reply fixed;
    uint32_t rows_got = 0;
    access_view_bench_load_fixture();
    access_view_bench_fill_long_acts(64, 600, 2048);
    CHECK(test, check_data_clean(ACCESS_TOOL_ACTS_LIST, 1, 0, &rows_got));
    CHECK(test, access_view_bench_reply_fixed(&fixed));
    CHECK_EQ_U64(test, fixed.overflow, 0u);
    CHECK_EQ_U64(test, fixed.bytes, 63773u);
    CHECK_EQ_U64(test, fixed.rows, 31u);
    CHECK_EQ_U64(test, data_rest_for(ACCESS_TOOL_ACTS_LIST), 34u);
    CHECK(test, check_data_clean(ACCESS_TOOL_ACTS_LIST, 1, 629, &rows_got));
    CHECK_EQ_U64(test, data_rest_for(ACCESS_TOOL_ACTS_LIST), 4u);
    CHECK(test, check_data_clean(ACCESS_TOOL_ACTS_LIST, 1, 640, &rows_got));
    CHECK_EQ_U64(test, rows_got, 23u);
    CHECK_EQ_U64(test, data_rest_for(ACCESS_TOOL_ACTS_LIST), 0u);
}

CTEST_SUITE("access_view_data",
            {"every_table_is_sound_and_told", t_every_table_is_sound_and_told},
            {"rows_for_screens_are_the_same_rows", t_rows_for_screens_are_the_same_rows},
            {"long_acts_stop_while_the_bytes_fit", t_long_acts_stop_while_the_bytes_fit})
