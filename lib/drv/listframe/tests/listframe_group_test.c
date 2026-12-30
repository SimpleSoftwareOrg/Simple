#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/listframe/tests/listframe_kit.h"

enum { SMALL_WHOLE = 10000, SMALL_PIECES = 3, LONG_WHOLE = 253960, LONG_PIECES = 65, ORDERS = 6, UNTOUCHED = 0xA5, HEADER_BYTES = 64 };

static unsigned char source[LONG_WHOLE];
static unsigned char target[LONG_WHOLE + 1];
static listframe_group group;
static listframe piece;

static void begin_group(uint32_t cap) {
    for (uint32_t index = 0; index < sizeof source; index++) {
        source[index] = index * 7u & UINT8_MAX;
    }
    memset(target, UNTOUCHED, sizeof target);
    listframe_group_begin(&group, target, cap);
}

static const listframe *piece_of(uint32_t whole, uint32_t number) {
    uint32_t begin = number * LISTFRAME_PIECE_BYTES;
    uint32_t rest = whole - begin;
    memset(&piece, 0, sizeof piece);
    piece.kind = LISTFRAME_PIECE;
    piece.count = rest < LISTFRAME_PIECE_BYTES ? rest : LISTFRAME_PIECE_BYTES;
    piece.bytes = source + begin;
    piece.body.piece = (listframe_piece){.list = 3, .writer = 12, .place = 4096, .whole = whole, .begin = begin};
    return &piece;
}

static void check_whole(ctest_t *test, uint32_t whole) {
    CHECK(test, memcmp(source, target, whole) == 0);
    CHECK_EQ_U64(test, target[whole], UNTOUCHED);
}

static void check_order(ctest_t *test, const uint32_t order[SMALL_PIECES], uint32_t times) {
    begin_group(SMALL_WHOLE);
    for (uint32_t index = 0; index < SMALL_PIECES * times; index++) {
        listframe_together want = index / times + 1u == SMALL_PIECES ? LISTFRAME_WHOLE : LISTFRAME_WAITS;
        CHECK_EQ_I64(test, listframe_group_take(&group, piece_of(SMALL_WHOLE, order[index / times])), want);
    }
    check_whole(test, SMALL_WHOLE);
}

static void t_a_group_comes_together_from_pieces_in_any_order(ctest_t *test) {
    static const uint32_t orders[ORDERS][SMALL_PIECES] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
    for (uint32_t index = 0; index < ORDERS; index++) {
        check_order(test, orders[index], 1);
        check_order(test, orders[index], 2);
    }
}

static void t_a_group_of_65_pieces(ctest_t *test) {
    begin_group(LONG_WHOLE);
    for (uint32_t left = LONG_PIECES; left > 0u; left--) {
        CHECK_EQ_I64(test, listframe_group_take(&group, piece_of(LONG_WHOLE, left - 1u)), left > 1u ? LISTFRAME_WAITS : LISTFRAME_WHOLE);
    }
    check_whole(test, LONG_WHOLE);
}

static void check_other(ctest_t *test, uint32_t list, uint32_t writer, uint64_t place) {
    (void)piece_of(SMALL_WHOLE, 1);
    piece.body.piece.list = list;
    piece.body.piece.writer = writer;
    piece.body.piece.place = place;
    CHECK_EQ_I64(test, listframe_group_take(&group, &piece), LISTFRAME_OTHER);
}

static void t_pieces_of_two_groups_are_never_mixed(ctest_t *test) {
    begin_group(LONG_WHOLE);
    CHECK_EQ_I64(test, listframe_group_take(&group, piece_of(SMALL_WHOLE, 0)), LISTFRAME_WAITS);
    check_other(test, 4, 12, 4096);
    check_other(test, 3, 13, 4096);
    check_other(test, 3, 12, 4104);
    CHECK_EQ_I64(test, listframe_group_take(&group, piece_of(SMALL_WHOLE + 8, 1)), LISTFRAME_OTHER);
    CHECK_EQ_U64(test, target[LISTFRAME_PIECE_BYTES], UNTOUCHED);
    CHECK_EQ_I64(test, listframe_group_take(&group, piece_of(SMALL_WHOLE, 1)), LISTFRAME_WAITS);
    CHECK_EQ_I64(test, listframe_group_take(&group, piece_of(SMALL_WHOLE, 2)), LISTFRAME_WHOLE);
    check_whole(test, SMALL_WHOLE);
}

static void t_a_group_that_is_too_large_is_not_begun(ctest_t *test) {
    begin_group(SMALL_WHOLE - 1);
    CHECK_EQ_I64(test, listframe_group_take(&group, piece_of(SMALL_WHOLE, 0)), LISTFRAME_NO_ROOM);
    CHECK_EQ_U64(test, target[0], UNTOUCHED);
    CHECK_EQ_I64(test, listframe_group_take(&group, piece_of(LISTFRAME_GROUP_LEAST, 0)), LISTFRAME_WHOLE);
    check_whole(test, LISTFRAME_GROUP_LEAST);
}

static void t_the_header_of_a_file_is_a_group_of_its_own(ctest_t *test) {
    begin_group(SMALL_WHOLE);
    (void)piece_of(HEADER_BYTES, 0);
    piece.body.piece.place = 0;
    CHECK_EQ_I64(test, listframe_group_take(&group, &piece), LISTFRAME_WHOLE);
    CHECK_EQ_I64(test, listframe_group_take(&group, piece_of(SMALL_WHOLE, 0)), LISTFRAME_OTHER);
    check_whole(test, HEADER_BYTES);
}

static void t_the_first_of_two_pieces_stays(ctest_t *test) {
    begin_group(SMALL_WHOLE);
    CHECK_EQ_I64(test, listframe_group_take(&group, piece_of(SMALL_WHOLE, 0)), LISTFRAME_WAITS);
    (void)piece_of(SMALL_WHOLE, 0);
    piece.bytes = source + 1;
    CHECK_EQ_I64(test, listframe_group_take(&group, &piece), LISTFRAME_WAITS);
    CHECK_EQ_I64(test, listframe_group_take(&group, piece_of(SMALL_WHOLE, 1)), LISTFRAME_WAITS);
    CHECK_EQ_I64(test, listframe_group_take(&group, piece_of(SMALL_WHOLE, 2)), LISTFRAME_WHOLE);
    CHECK_EQ_I64(test, listframe_group_take(&group, piece_of(SMALL_WHOLE, 1)), LISTFRAME_WHOLE);
    check_whole(test, SMALL_WHOLE);
}

static void t_what_is_no_sound_piece_is_not_taken(ctest_t *test) {
    begin_group(SMALL_WHOLE);
    (void)piece_of(SMALL_WHOLE, 0);
    piece.body.piece.begin = 8;
    CHECK_EQ_I64(test, listframe_group_take(&group, &piece), LISTFRAME_OTHER);
    CHECK_EQ_I64(test, listframe_group_take(&group, listframe_kit_frame(LISTFRAME_KIT_SAMPLE, LISTFRAME_VOTE)), LISTFRAME_OTHER);
    (void)piece_of(SMALL_WHOLE, 0);
    piece.kind = LISTFRAME_VOTE;
    CHECK_EQ_I64(test, listframe_group_take(&group, &piece), LISTFRAME_OTHER);
    CHECK_EQ_U64(test, target[0], UNTOUCHED);
    check_order(test, (const uint32_t[SMALL_PIECES]){0, 1, 2}, 1);
}

CTEST_SUITE("listframe_group",
            {"a_group_comes_together_from_pieces_in_any_order", t_a_group_comes_together_from_pieces_in_any_order},
            {"a_group_of_65_pieces", t_a_group_of_65_pieces},
            {"pieces_of_two_groups_are_never_mixed", t_pieces_of_two_groups_are_never_mixed},
            {"a_group_that_is_too_large_is_not_begun", t_a_group_that_is_too_large_is_not_begun},
            {"the_header_of_a_file_is_a_group_of_its_own", t_the_header_of_a_file_is_a_group_of_its_own},
            {"the_first_of_two_pieces_stays", t_the_first_of_two_pieces_stays},
            {"what_is_no_sound_piece_is_not_taken", t_what_is_no_sound_piece_is_not_taken})
