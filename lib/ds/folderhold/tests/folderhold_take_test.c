#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/folderhold/folderhold.h"
#include "lib/ds/folderhold/tests/folderhold_kit.h"

enum { HOLDER = 7, OTHER = 8, THIRD = 9, LAST = FOLDERHOLD_PATHS_MOST - 1 };

static const char *g_many[FOLDERHOLD_PATHS_MOST] = {"a00", "a01", "a02", "a03", "a04", "a05", "a06", "a07", "a08", "a09", "a10",
                                                    "a11", "a12", "a13", "a14", "a15", "a16", "a17", "a18", "a19", "a20", "a21",
                                                    "a22", "a23", "a24", "a25", "a26", "a27", "a28", "a29", "a30", "held"};

static folderhold *begin_held(void) {
    folderhold *book = folderhold_kit_begin();
    (void)folderhold_kit_take(HOLDER, FOLDERHOLD_RESERVED, "lib/ds/item");
    folderhold_kit_remember();
    return book;
}

static folderhold_answer held_by(uint64_t owner, const char *path, uint32_t index) {
    return (folderhold_answer){.owner = owner, .path = core_str_from_cstr(path), .rc = FOLDERHOLD_HELD, .index = index};
}

static void check_same(ctest_t *test, folderhold_answer answer, folderhold_answer wanted) {
    CHECK_EQ_U64(test, answer.rc, wanted.rc);
    CHECK_EQ_U64(test, answer.index, wanted.index);
    CHECK_EQ_U64(test, answer.owner, wanted.owner);
    CHECK_EQ_MEM(test, answer.path.ptr, answer.path.len, wanted.path.ptr, wanted.path.len);
    CHECK(test, folderhold_kit_unchanged());
}

static void t_a_folder_below_and_a_folder_above_are_refused(ctest_t *test) {
    static const char *const paths[] = {"lib/ds/item", "lib/ds/item/src", "lib/ds", "lib"};
    begin_held();
    for (uint32_t index = 0; index < sizeof paths / sizeof paths[0]; index++) {
        check_same(test, folderhold_kit_take(OTHER, FOLDERHOLD_RESERVED, paths[index]), held_by(HOLDER, "lib/ds/item", 0));
    }
}

static void t_a_name_that_only_begins_the_same_is_free(ctest_t *test) {
    static const char *const paths[] = {"lib/ds/itembook", "lib/ds/ite", "lib/ds/item.c", "lib/ds/Item", "tools"};
    folderhold *book = begin_held();
    for (uint32_t index = 0; index < sizeof paths / sizeof paths[0]; index++) {
        CHECK_EQ_U64(test, folderhold_kit_take(OTHER, FOLDERHOLD_RESERVED, paths[index]).rc, FOLDERHOLD_TAKEN);
        CHECK_EQ_U64(test, book->count, index + 2);
    }
}

static void t_all_or_nothing(ctest_t *test) {
    folderhold *book = folderhold_kit_begin();
    (void)folderhold_kit_take(HOLDER, FOLDERHOLD_RESERVED, "held/here");
    folderhold_kit_remember();
    g_many[LAST] = "held";
    check_same(test, folderhold_kit_list(OTHER, FOLDERHOLD_RESERVED, g_many, FOLDERHOLD_PATHS_MOST), held_by(HOLDER, "held/here", LAST));
    CHECK_EQ_U64(test, book->count, 1);
    g_many[LAST] = "holding";
    CHECK_EQ_U64(test, folderhold_kit_list(OTHER, FOLDERHOLD_RESERVED, g_many, FOLDERHOLD_PATHS_MOST).rc, FOLDERHOLD_TAKEN);
    CHECK_EQ_U64(test, book->count, FOLDERHOLD_PATHS_MOST + 1);
}

static void t_the_first_held_path_is_named(ctest_t *test) {
    static const char *const wanted[] = {"x", "c", "b"};
    (void)folderhold_kit_begin();
    (void)folderhold_kit_take(HOLDER, FOLDERHOLD_RESERVED, "a");
    (void)folderhold_kit_take(HOLDER, FOLDERHOLD_RESERVED, "b");
    (void)folderhold_kit_take(THIRD, FOLDERHOLD_RESERVED, "c");
    folderhold_kit_remember();
    check_same(test, folderhold_kit_list(OTHER, FOLDERHOLD_RESERVED, wanted, 3), held_by(THIRD, "c", 1));
}

static void t_an_owner_is_never_in_his_own_way(ctest_t *test) {
    folderhold *book = begin_held();
    CHECK_EQ_U64(test, folderhold_kit_take(HOLDER, FOLDERHOLD_RESERVED, "lib/ds").rc, FOLDERHOLD_TAKEN);
    CHECK_EQ_U64(test, folderhold_kit_take(HOLDER, FOLDERHOLD_RESERVED, "lib/ds/item/src").rc, FOLDERHOLD_TAKEN);
    CHECK_EQ_U64(test, book->count, 3);
}

static void t_the_same_path_twice_is_one_row(ctest_t *test) {
    static const char *const twice[] = {"lib", "lib"};
    folderhold *book = folderhold_kit_begin();
    CHECK_EQ_U64(test, folderhold_kit_list(1, FOLDERHOLD_RESERVED, twice, 2).rc, FOLDERHOLD_TAKEN);
    CHECK_EQ_U64(test, book->count, 1);
    CHECK_EQ_U64(test, folderhold_kit_take(1, FOLDERHOLD_RESERVED, "lib").rc, FOLDERHOLD_TAKEN);
    CHECK_EQ_U64(test, book->count, 1);
}

static void t_the_rows_of_an_owner_stand_together_in_their_order(ctest_t *test) {
    (void)folderhold_kit_begin();
    (void)folderhold_kit_take(1, FOLDERHOLD_RESERVED, "a");
    (void)folderhold_kit_take(2, FOLDERHOLD_RESERVED, "b");
    (void)folderhold_kit_take(1, FOLDERHOLD_EXPECTED, "c");
    (void)folderhold_kit_take(2, FOLDERHOLD_RESERVED, "d");
    (void)folderhold_kit_take(2, FOLDERHOLD_RESERVED, "e");
    CHECK(test, folderhold_kit_row_is(0, 1, FOLDERHOLD_RESERVED, "a"));
    CHECK(test, folderhold_kit_row_is(1, 1, FOLDERHOLD_EXPECTED, "c"));
    CHECK(test, folderhold_kit_row_is(2, 2, FOLDERHOLD_RESERVED, "b"));
    CHECK(test, folderhold_kit_row_is(3, 2, FOLDERHOLD_RESERVED, "d"));
    CHECK(test, folderhold_kit_row_is(4, 2, FOLDERHOLD_RESERVED, "e"));
}

static void t_ask_changes_nothing(ctest_t *test) {
    const folderhold *book = begin_held();
    core_str_t path = core_str_from_cstr("tools");
    folderhold_wish wish = {.owner = OTHER, .paths = &path, .count = 1, .kind = FOLDERHOLD_RESERVED};
    CHECK_EQ_U64(test, folderhold_ask(book, &wish).rc, FOLDERHOLD_TAKEN);
    CHECK(test, folderhold_kit_unchanged());
    path = core_str_from_cstr("lib");
    check_same(test, folderhold_ask(book, &wish), held_by(HOLDER, "lib/ds/item", 0));
}

CTEST_SUITE("folderhold_take",
            {"a_folder_below_and_a_folder_above_are_refused", t_a_folder_below_and_a_folder_above_are_refused},
            {"a_name_that_only_begins_the_same_is_free", t_a_name_that_only_begins_the_same_is_free},
            {"all_or_nothing", t_all_or_nothing},
            {"the_first_held_path_is_named", t_the_first_held_path_is_named},
            {"an_owner_is_never_in_his_own_way", t_an_owner_is_never_in_his_own_way},
            {"the_same_path_twice_is_one_row", t_the_same_path_twice_is_one_row},
            {"the_rows_of_an_owner_stand_together_in_their_order", t_the_rows_of_an_owner_stand_together_in_their_order},
            {"ask_changes_nothing", t_ask_changes_nothing})
