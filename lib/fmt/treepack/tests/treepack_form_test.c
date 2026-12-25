#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/treepack/tests/treepack_kit.h"

enum {
    EMPTY_BYTES = 77,
    LONG_FIRST = 200,
    LONG_TAIL = 55,
    LONG_BYTES = 418,
    ROWS_AT = 74,
    BUF_ROOM = 512,
    SMALL_ROOM = 220,
    FIT_ROOM = 221
};

static treepack_kit_tree g_old;
static treepack_kit_tree g_new;
static treepack_kit_room g_room;
static treerows_overlay g_overlay;
static char g_storage[BUF_ROOM];
static char g_long_first[LONG_FIRST + 1];
static char g_long_second[LONG_FIRST + LONG_TAIL + 1];
static uint8_t g_whole[TREEPACK_KIT_WHOLE_BYTES];
static uint8_t g_step[TREEPACK_KIT_STEP_BYTES];

static void t_the_whole_form_has_these_bytes(ctest_t *test) {
    core_buf_t buffer;
    treerows_view view;
    treerows_base result;
    treepack_kit_old(&g_old);
    treepack_kit_room_begin(&g_room);
    treepack_kit_fill_whole(g_whole);
    view = treepack_kit_view(&g_old);
    CHECK(test, core_buf_init(&buffer, g_storage, sizeof g_storage));
    CHECK_EQ_U64(test, treepack_write_whole(&buffer, &view), TREEPACK_FINE);
    CHECK_EQ_U64(test, core_buf_len(&buffer), sizeof g_whole);
    CHECK(test, memcmp(core_buf_cstr(&buffer), g_whole, sizeof g_whole) == 0);
    CHECK_EQ_U64(test, treepack_apply(core_buf_str(&buffer), NULL, &g_room.room, &result), TREEPACK_FINE);
    CHECK(test, treepack_kit_same(&result, &g_old.base));
}

static void t_the_difference_has_these_bytes(ctest_t *test) {
    core_buf_t buffer;
    treerows_view old_view;
    treerows_view new_view;
    treerows_base result;
    treepack_kit_old(&g_old);
    treepack_kit_new(&g_new);
    treepack_kit_room_begin(&g_room);
    treepack_kit_fill_step(g_step);
    old_view = treepack_kit_view(&g_old);
    new_view = treepack_kit_view(&g_new);
    CHECK(test, core_buf_init(&buffer, g_storage, sizeof g_storage));
    CHECK_EQ_U64(test, treepack_write_difference(&buffer, &old_view, &new_view), TREEPACK_FINE);
    CHECK_EQ_U64(test, core_buf_len(&buffer), sizeof g_step);
    CHECK(test, memcmp(core_buf_cstr(&buffer), g_step, sizeof g_step) == 0);
    CHECK_EQ_U64(test, treepack_apply(core_buf_str(&buffer), &g_old.base, &g_room.room, &result), TREEPACK_FINE);
    CHECK(test, treepack_kit_same(&result, &g_new.base));
}

static void t_nothing_and_no_change_are_short(ctest_t *test) {
    static const uint8_t empty_digest[TREEROWS_DIGEST_BYTES] = {
        0xe3, 0xb0, 0xc4, 0x42, 0x98, 0xfc, 0x1c, 0x14, 0x9a, 0xfb, 0xf4, 0xc8, 0x99, 0x6f, 0xb9, 0x24,
        0x27, 0xae, 0x41, 0xe4, 0x64, 0x9b, 0x93, 0x4c, 0xa4, 0x95, 0x99, 0x1b, 0x78, 0x52, 0xb8, 0x55};
    core_buf_t buffer;
    treerows_view empty_view = {.overlay = NULL};
    treerows_view old_view;
    treerows_base result;
    treepack_kit_old(&g_old);
    treepack_kit_room_begin(&g_room);
    old_view = treepack_kit_view(&g_old);
    CHECK(test, core_buf_init(&buffer, g_storage, sizeof g_storage));
    CHECK_EQ_U64(test, treepack_write_whole(&buffer, &empty_view), TREEPACK_FINE);
    CHECK_EQ_U64(test, core_buf_len(&buffer), EMPTY_BYTES);
    CHECK(test, memcmp(core_buf_cstr(&buffer) + 10, empty_digest, sizeof empty_digest) == 0);
    CHECK_EQ_U64(test, treepack_apply(core_buf_str(&buffer), NULL, &g_room.room, &result), TREEPACK_FINE);
    CHECK_EQ_U64(test, result.count, 0);
    CHECK(test, core_buf_init(&buffer, g_storage, sizeof g_storage));
    CHECK_EQ_U64(test, treepack_write_difference(&buffer, &old_view, &old_view), TREEPACK_FINE);
    CHECK_EQ_U64(test, core_buf_len(&buffer), EMPTY_BYTES);
    CHECK_EQ_U64(test, treepack_apply(core_buf_str(&buffer), &g_old.base, &g_room.room, &result), TREEPACK_FINE);
    CHECK(test, treepack_kit_same(&result, &g_old.base));
}

static void t_a_change_on_top_is_the_same_as_a_new_version(ctest_t *test) {
    core_buf_t buffer;
    treerows_view old_view;
    treerows_view changed_view;
    treerows_row two_c = treepack_kit_row(TREEROWS_EXECUTABLE, 6, 0x44);
    treerows_row two_h = treepack_kit_row(TREEROWS_PLAIN, 5, 0x22);
    treerows_row gone = treepack_kit_row(TREEROWS_GONE, 0, 0);
    treepack_kit_old(&g_old);
    treepack_kit_fill_step(g_step);
    memset(&g_overlay, 0, sizeof g_overlay);
    CHECK_EQ_U64(test, treerows_set(&g_overlay, core_str_from_cstr("a/two.c"), &two_c), TREEROWS_SET);
    CHECK_EQ_U64(test, treerows_set(&g_overlay, core_str_from_cstr("a/two.h"), &two_h), TREEROWS_SET);
    CHECK_EQ_U64(test, treerows_set(&g_overlay, core_str_from_cstr("b"), &gone), TREEROWS_SET);
    old_view = treepack_kit_view(&g_old);
    changed_view = (treerows_view){g_old.base, &g_overlay};
    CHECK(test, core_buf_init(&buffer, g_storage, sizeof g_storage));
    CHECK_EQ_U64(test, treepack_write_difference(&buffer, &old_view, &changed_view), TREEPACK_FINE);
    CHECK_EQ_U64(test, core_buf_len(&buffer), sizeof g_step);
    CHECK(test, memcmp(core_buf_cstr(&buffer), g_step, sizeof g_step) == 0);
}

static void t_a_size_stands_low_byte_first(ctest_t *test) {
    static const uint8_t expected[] = {
        1, 0, 1, 's', 0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01,
        0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11,
        0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11,
        0, 0, 0};
    core_buf_t buffer;
    treerows_view view;
    treerows_base result;
    treerows_row row = treepack_kit_row(TREEROWS_PLAIN, 0x0102030405060708u, 0x11);
    treepack_kit_begin(&g_old);
    treepack_kit_room_begin(&g_room);
    CHECK(test, treepack_kit_put(&g_old, "s", &row));
    view = treepack_kit_view(&g_old);
    CHECK(test, core_buf_init(&buffer, g_storage, sizeof g_storage));
    CHECK_EQ_U64(test, treepack_write_whole(&buffer, &view), TREEPACK_FINE);
    CHECK_EQ_U64(test, core_buf_len(&buffer), ROWS_AT + sizeof expected);
    CHECK(test, memcmp(core_buf_cstr(&buffer) + ROWS_AT, expected, sizeof expected) == 0);
    CHECK_EQ_U64(test, treepack_apply(core_buf_str(&buffer), NULL, &g_room.room, &result), TREEPACK_FINE);
    CHECK_EQ_U64(test, result.count, 1);
    CHECK_EQ_U64(test, result.rows[0].size, row.size);
}

static void t_the_longest_paths_come_back(ctest_t *test) {
    core_buf_t buffer;
    treerows_view view;
    treerows_base result;
    treerows_row first = treepack_kit_row(TREEROWS_PLAIN, 1, 1);
    treerows_row second = treepack_kit_row(TREEROWS_PLAIN, 2, 2);
    memset(g_long_first, 'p', LONG_FIRST);
    g_long_first[LONG_FIRST] = '\0';
    memset(g_long_second, 'p', LONG_FIRST);
    memset(g_long_second + LONG_FIRST, 'q', LONG_TAIL);
    g_long_second[LONG_FIRST + LONG_TAIL] = '\0';
    treepack_kit_begin(&g_old);
    treepack_kit_room_begin(&g_room);
    CHECK(test, treepack_kit_put(&g_old, g_long_first, &first));
    CHECK(test, treepack_kit_put(&g_old, g_long_second, &second));
    view = treepack_kit_view(&g_old);
    CHECK(test, core_buf_init(&buffer, g_storage, sizeof g_storage));
    CHECK_EQ_U64(test, treepack_write_whole(&buffer, &view), TREEPACK_FINE);
    CHECK_EQ_U64(test, core_buf_len(&buffer), LONG_BYTES);
    CHECK_EQ_U64(test, treepack_apply(core_buf_str(&buffer), NULL, &g_room.room, &result), TREEPACK_FINE);
    CHECK(test, treepack_kit_same(&result, &g_old.base));
}

static void t_a_small_buffer_stays_as_it_was(ctest_t *test) {
    core_buf_t buffer;
    treerows_view view;
    treepack_kit_old(&g_old);
    treepack_kit_fill_whole(g_whole);
    view = treepack_kit_view(&g_old);
    CHECK(test, core_buf_init(&buffer, g_storage, SMALL_ROOM));
    core_buf_put_char(&buffer, 'x');
    CHECK_EQ_U64(test, treepack_write_whole(&buffer, &view), TREEPACK_NO_ROOM);
    CHECK_EQ_U64(test, core_buf_len(&buffer), 1);
    CHECK(test, core_buf_overflow(&buffer));
    CHECK_EQ_U64(test, (unsigned char)core_buf_cstr(&buffer)[0], 'x');
    CHECK(test, core_buf_init(&buffer, g_storage, FIT_ROOM));
    core_buf_put_char(&buffer, 'x');
    CHECK_EQ_U64(test, treepack_write_whole(&buffer, &view), TREEPACK_FINE);
    CHECK_EQ_U64(test, core_buf_len(&buffer), sizeof g_whole + 1u);
    CHECK_EQ_U64(test, (unsigned char)core_buf_cstr(&buffer)[0], 'x');
    CHECK(test, memcmp(core_buf_cstr(&buffer) + 1, g_whole, sizeof g_whole) == 0);
}

static void t_an_unsound_tree_is_not_written(ctest_t *test) {
    core_buf_t buffer;
    treerows_view old_view;
    treerows_view bad_view;
    treerows_row bad_row = treepack_kit_row(TREEROWS_PLAIN, 1, 0x55);
    treepack_kit_old(&g_old);
    memset(&g_overlay, 0, sizeof g_overlay);
    CHECK_EQ_U64(test, treerows_set(&g_overlay, core_str_from_cstr("b/c"), &bad_row), TREEROWS_SET);
    old_view = treepack_kit_view(&g_old);
    bad_view = (treerows_view){g_old.base, &g_overlay};
    CHECK(test, core_buf_init(&buffer, g_storage, sizeof g_storage));
    CHECK_EQ_U64(test, treepack_write_whole(&buffer, &bad_view), TREEPACK_NOT_SOUND);
    CHECK_EQ_U64(test, core_buf_len(&buffer), 0);
    CHECK_EQ_U64(test, treepack_write_difference(&buffer, &old_view, &bad_view), TREEPACK_NOT_SOUND);
    CHECK_EQ_U64(test, core_buf_len(&buffer), 0);
    CHECK_EQ_U64(test, treepack_write_difference(&buffer, &bad_view, &old_view), TREEPACK_NOT_SOUND);
    CHECK_EQ_U64(test, core_buf_len(&buffer), 0);
}

static void t_the_head_names_form_and_digests(ctest_t *test) {
    static const treepack_head empty_head = {0};
    treepack_head head;
    core_str_t whole_text;
    core_str_t step_text;
    treepack_kit_fill_whole(g_whole);
    treepack_kit_fill_step(g_step);
    whole_text = (core_str_t){(const char *)g_whole, sizeof g_whole};
    step_text = (core_str_t){(const char *)g_step, sizeof g_step};
    CHECK_EQ_U64(test, treepack_head_read(whole_text, &head), TREEPACK_FINE);
    CHECK_EQ_U64(test, head.form, TREEPACK_WHOLE);
    CHECK(test, memcmp(head.result, g_whole + 10, TREEROWS_DIGEST_BYTES) == 0);
    CHECK(test, memcmp(head.base, g_whole + 42, TREEROWS_DIGEST_BYTES) == 0);
    CHECK_EQ_U64(test, treepack_head_read(step_text, &head), TREEPACK_FINE);
    CHECK_EQ_U64(test, head.form, TREEPACK_DIFFERENCE);
    CHECK(test, memcmp(head.result, g_step + 10, TREEROWS_DIGEST_BYTES) == 0);
    CHECK(test, memcmp(head.base, g_step + 42, TREEROWS_DIGEST_BYTES) == 0);
    g_whole[9] = 3;
    CHECK_EQ_U64(test, treepack_head_read(whole_text, &head), TREEPACK_UNKNOWN_FORM);
    CHECK(test, memcmp(&head, &empty_head, sizeof head) == 0);
}

static void t_high_bytes_keep_byte_order(ctest_t *test) {
    core_buf_t buffer;
    treerows_view view;
    treerows_base result;
    treerows_row first = treepack_kit_row(TREEROWS_PLAIN, 1, 1);
    treerows_row second = treepack_kit_row(TREEROWS_PLAIN, 2, 2);
    treepack_kit_begin(&g_old);
    treepack_kit_room_begin(&g_room);
    CHECK(test, treepack_kit_put(&g_old, "\x7f", &first));
    CHECK(test, treepack_kit_put(&g_old, "\xff", &second));
    view = treepack_kit_view(&g_old);
    CHECK(test, core_buf_init(&buffer, g_storage, sizeof g_storage));
    CHECK_EQ_U64(test, treepack_write_whole(&buffer, &view), TREEPACK_FINE);
    CHECK_EQ_U64(test, treepack_apply(core_buf_str(&buffer), NULL, &g_room.room, &result), TREEPACK_FINE);
    CHECK(test, treepack_kit_same(&result, &g_old.base));
}

CTEST_SUITE("treepack_form",
            {"the_whole_form_has_these_bytes", t_the_whole_form_has_these_bytes},
            {"the_difference_has_these_bytes", t_the_difference_has_these_bytes},
            {"nothing_and_no_change_are_short", t_nothing_and_no_change_are_short},
            {"a_change_on_top_is_the_same_as_a_new_version", t_a_change_on_top_is_the_same_as_a_new_version},
            {"a_size_stands_low_byte_first", t_a_size_stands_low_byte_first},
            {"the_longest_paths_come_back", t_the_longest_paths_come_back},
            {"a_small_buffer_stays_as_it_was", t_a_small_buffer_stays_as_it_was},
            {"an_unsound_tree_is_not_written", t_an_unsound_tree_is_not_written},
            {"the_head_names_form_and_digests", t_the_head_names_form_and_digests},
            {"high_bytes_keep_byte_order", t_high_bytes_keep_byte_order})
