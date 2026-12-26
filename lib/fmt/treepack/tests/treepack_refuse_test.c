#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/treepack/tests/treepack_kit.h"

enum {
    LONG_FIRST = 200,
    LONG_TAIL = 55,
    LONG_BYTES = 418,
    BUF_ROOM = 512
};

typedef struct room_bounds {
    uint32_t rows;
    uint32_t paths;
} room_bounds;

static treepack_kit_tree g_old;
static treepack_kit_tree g_new;
static treepack_kit_room g_room;
static uint8_t g_whole[TREEPACK_KIT_WHOLE_BYTES];
static uint8_t g_step[TREEPACK_KIT_STEP_BYTES];
static uint8_t g_extra[TREEPACK_KIT_WHOLE_BYTES + 1];
static uint8_t g_long_data[LONG_BYTES];
static char g_storage[BUF_ROOM];
static char g_long_first[LONG_FIRST + 1];
static char g_long_second[LONG_FIRST + LONG_TAIL + 1];

static void check_refuse(ctest_t *test, core_str_t text, const treerows_base *base, treepack_fault expected) {
    treerows_base result;
    treepack_kit_room_begin(&g_room);
    CHECK_EQ_U64(test, treepack_apply(text, base, &g_room.room, &result), expected);
    CHECK(test, treepack_kit_zero_base(&result));
}

static void check_room(ctest_t *test, core_str_t text, const treerows_base *base, room_bounds bounds) {
    treerows_base result;
    treepack_fault fault;
    treepack_kit_room_begin(&g_room);
    g_room.room.row_room = bounds.rows;
    g_room.room.path_room = bounds.paths;
    fault = treepack_apply(text, base, &g_room.room, &result);
    if (bounds.rows < 3u || (base == NULL && bounds.paths < 15u) || (base != NULL && bounds.paths < 21u)) {
        CHECK_EQ_U64(test, fault, TREEPACK_NO_ROOM);
        CHECK(test, treepack_kit_zero_base(&result));
    } else {
        CHECK_EQ_U64(test, fault, TREEPACK_FINE);
    }
}

static void t_every_cut_is_refused(ctest_t *test) {
    treepack_kit_old(&g_old);
    treepack_kit_fill_whole(g_whole);
    treepack_kit_fill_step(g_step);
    for (size_t length = 0; length < sizeof g_whole; length++) {
        check_refuse(test, (core_str_t){(const char *)g_whole, length}, NULL, TREEPACK_CUT_OFF);
    }
    for (size_t length = 0; length < sizeof g_step; length++) {
        check_refuse(test, (core_str_t){(const char *)g_step, length}, &g_old.base, TREEPACK_CUT_OFF);
    }
}

static void t_a_wrong_base_is_refused(ctest_t *test) {
    core_str_t step_text = {(const char *)g_step, sizeof g_step};
    treepack_kit_new(&g_new);
    treepack_kit_fill_step(g_step);
    check_refuse(test, step_text, &g_new.base, TREEPACK_OTHER_BASE);
    check_refuse(test, step_text, NULL, TREEPACK_OTHER_BASE);
}

static void t_the_result_is_checked(ctest_t *test) {
    core_str_t whole_text = {(const char *)g_whole, sizeof g_whole};
    core_str_t step_text = {(const char *)g_step, sizeof g_step};
    treepack_kit_old(&g_old);
    treepack_kit_fill_whole(g_whole);
    g_whole[84] = 4;
    check_refuse(test, whole_text, NULL, TREEPACK_OTHER_RESULT);
    treepack_kit_fill_whole(g_whole);
    g_whole[92] = 0x12;
    check_refuse(test, whole_text, NULL, TREEPACK_OTHER_RESULT);
    treepack_kit_fill_whole(g_whole);
    g_whole[10] ^= 1u;
    check_refuse(test, whole_text, NULL, TREEPACK_OTHER_RESULT);
    treepack_kit_fill_step(g_step);
    g_step[92] = 0x45;
    check_refuse(test, step_text, &g_old.base, TREEPACK_OTHER_RESULT);
}

static void t_another_form_is_refused(ctest_t *test) {
    core_str_t whole_text = {(const char *)g_whole, sizeof g_whole};
    treepack_kit_fill_whole(g_whole);
    g_whole[0] = 'x';
    check_refuse(test, whole_text, NULL, TREEPACK_UNKNOWN_FORM);
    treepack_kit_fill_whole(g_whole);
    g_whole[8] = 2;
    check_refuse(test, whole_text, NULL, TREEPACK_UNKNOWN_FORM);
    treepack_kit_fill_whole(g_whole);
    g_whole[9] = 0;
    check_refuse(test, whole_text, NULL, TREEPACK_UNKNOWN_FORM);
    treepack_kit_fill_whole(g_whole);
    g_whole[9] = 3;
    check_refuse(test, whole_text, NULL, TREEPACK_UNKNOWN_FORM);
    treepack_kit_fill_whole(g_whole);
    g_whole[42] = 1;
    check_refuse(test, whole_text, NULL, TREEPACK_UNKNOWN_FORM);
}

static void t_one_way_to_write_a_row(ctest_t *test) {
    static const size_t places[] = {74, 75, 125, 127, 127, 175, 216, 217};
    static const uint8_t values[] = {5, 1, 8, 'o', 'n', 'a', 1, 1};
    core_str_t whole_text = {(const char *)g_whole, sizeof g_whole};
    for (size_t index = 0; index < sizeof places / sizeof places[0]; index++) {
        treepack_kit_fill_whole(g_whole);
        g_whole[places[index]] = values[index];
        check_refuse(test, whole_text, NULL, TREEPACK_BAD_ROW);
    }
    treepack_kit_fill_whole(g_whole);
    g_whole[125] = 1;
    g_whole[127] = '/';
    check_refuse(test, whole_text, NULL, TREEPACK_BAD_ROW);
}

static void t_a_row_that_changes_nothing_is_refused(ctest_t *test) {
    core_str_t step_text = {(const char *)g_step, sizeof g_step};
    treepack_kit_old(&g_old);
    treepack_kit_fill_step(g_step);
    g_step[171] = 'c';
    check_refuse(test, step_text, &g_old.base, TREEPACK_BAD_ROW);
    treepack_kit_fill_step(g_step);
    g_step[84] = 5;
    memset(g_step + 92, 0x22, TREEROWS_DIGEST_BYTES);
    check_refuse(test, step_text, &g_old.base, TREEPACK_BAD_ROW);
}

static void t_a_path_above_255_is_refused(ctest_t *test) {
    core_buf_t buffer;
    treerows_view view;
    treerows_row first = treepack_kit_row(TREEROWS_PLAIN, 1, 1);
    treerows_row second = treepack_kit_row(TREEROWS_PLAIN, 2, 2);
    memset(g_long_first, 'p', LONG_FIRST);
    g_long_first[LONG_FIRST] = '\0';
    memset(g_long_second, 'p', LONG_FIRST);
    memset(g_long_second + LONG_FIRST, 'q', LONG_TAIL);
    g_long_second[LONG_FIRST + LONG_TAIL] = '\0';
    treepack_kit_begin(&g_old);
    CHECK(test, treepack_kit_put(&g_old, g_long_first, &first));
    CHECK(test, treepack_kit_put(&g_old, g_long_second, &second));
    view = treepack_kit_view(&g_old);
    CHECK(test, core_buf_init(&buffer, g_storage, sizeof g_storage));
    CHECK_EQ_U64(test, treepack_write_whole(&buffer, &view), TREEPACK_FINE);
    CHECK_EQ_U64(test, core_buf_len(&buffer), LONG_BYTES);
    memcpy(g_long_data, core_buf_cstr(&buffer), LONG_BYTES);
    g_long_data[319] = 56;
    check_refuse(test, (core_str_t){(const char *)g_long_data, sizeof g_long_data}, NULL, TREEPACK_BAD_ROW);
}

static void t_an_unsound_result_is_refused(ctest_t *test) {
    core_str_t whole_text = {(const char *)g_whole, sizeof g_whole};
    treepack_kit_fill_whole(g_whole);
    g_whole[172] = TREEROWS_REPOSITORY;
    check_refuse(test, whole_text, NULL, TREEPACK_NOT_SOUND);
    treepack_kit_fill_whole(g_whole);
    g_whole[125] = 7;
    g_whole[127] = '/';
    check_refuse(test, whole_text, NULL, TREEPACK_NOT_SOUND);
}

static void t_bytes_behind_the_end_are_refused(ctest_t *test) {
    treepack_kit_fill_whole(g_whole);
    memcpy(g_extra, g_whole, sizeof g_whole);
    g_extra[sizeof g_whole] = 0;
    check_refuse(test, (core_str_t){(const char *)g_extra, sizeof g_extra}, NULL, TREEPACK_BYTES_AFTER_END);
}

static void t_the_room_is_enough_or_not(ctest_t *test) {
    core_str_t whole_text = {(const char *)g_whole, sizeof g_whole};
    core_str_t step_text = {(const char *)g_step, sizeof g_step};
    treepack_kit_old(&g_old);
    treepack_kit_fill_whole(g_whole);
    treepack_kit_fill_step(g_step);
    check_room(test, whole_text, NULL, (room_bounds){2, 100});
    check_room(test, whole_text, NULL, (room_bounds){3, 14});
    check_room(test, whole_text, NULL, (room_bounds){3, 15});
    check_room(test, step_text, &g_old.base, (room_bounds){2, 100});
    check_room(test, step_text, &g_old.base, (room_bounds){3, 20});
    check_room(test, step_text, &g_old.base, (room_bounds){3, 21});
}

CTEST_SUITE("treepack_refuse",
            {"every_cut_is_refused", t_every_cut_is_refused},
            {"a_wrong_base_is_refused", t_a_wrong_base_is_refused},
            {"the_result_is_checked", t_the_result_is_checked},
            {"another_form_is_refused", t_another_form_is_refused},
            {"one_way_to_write_a_row", t_one_way_to_write_a_row},
            {"a_row_that_changes_nothing_is_refused", t_a_row_that_changes_nothing_is_refused},
            {"a_path_above_255_is_refused", t_a_path_above_255_is_refused},
            {"an_unsound_result_is_refused", t_an_unsound_result_is_refused},
            {"bytes_behind_the_end_are_refused", t_bytes_behind_the_end_are_refused},
            {"the_room_is_enough_or_not", t_the_room_is_enough_or_not})
