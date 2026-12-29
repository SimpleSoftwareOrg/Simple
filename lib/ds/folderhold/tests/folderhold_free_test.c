#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/folderhold/folderhold.h"
#include "lib/ds/folderhold/tests/folderhold_kit.h"

enum { BOTH = FOLDERHOLD_RESERVED | FOLDERHOLD_EXPECTED };

static void t_free_gives_back_all_of_one_owner_and_nothing_else(ctest_t *test) {
    folderhold *book = folderhold_kit_begin();
    (void)folderhold_kit_take(1, FOLDERHOLD_RESERVED, "a");
    (void)folderhold_kit_take(2, FOLDERHOLD_RESERVED, "b");
    (void)folderhold_kit_take(1, FOLDERHOLD_EXPECTED, "c");
    (void)folderhold_kit_take(3, FOLDERHOLD_RESERVED, "d");
    CHECK_EQ_U64(test, folderhold_kit_free(book, 1), 2);
    folderhold_kit_remember();
    CHECK_EQ_U64(test, book->count, 2);
    CHECK(test, folderhold_kit_row_is(0, 2, FOLDERHOLD_RESERVED, "b"));
    CHECK(test, folderhold_kit_row_is(1, 3, FOLDERHOLD_RESERVED, "d"));
    CHECK(test, folderhold_kit_zero_from(2));
    CHECK_EQ_U64(test, folderhold_kit_free(book, 1), 0);
    CHECK_EQ_U64(test, folderhold_kit_free(book, 0), 0);
    CHECK(test, folderhold_kit_unchanged());
    CHECK_EQ_U64(test, folderhold_kit_take(9, FOLDERHOLD_RESERVED, "a").rc, FOLDERHOLD_TAKEN);
}

static void t_a_freed_book_is_the_empty_book(ctest_t *test) {
    folderhold *book = folderhold_kit_begin();
    folderhold_kit_remember();
    (void)folderhold_kit_many(1, FOLDERHOLD_RESERVED, "lib", FOLDERHOLD_PATHS_MOST);
    CHECK_EQ_U64(test, folderhold_kit_free(book, 1), FOLDERHOLD_PATHS_MOST);
    CHECK(test, folderhold_kit_unchanged());
}

static void t_reserved_and_expected_by_one_owner(ctest_t *test) {
    folderhold *book = folderhold_kit_begin();
    (void)folderhold_kit_take(1, FOLDERHOLD_EXPECTED, "lib");
    folderhold_kit_remember();
    CHECK_EQ_U64(test, folderhold_kit_take(1, FOLDERHOLD_RESERVED, "lib").rc, FOLDERHOLD_TAKEN);
    CHECK_EQ_U64(test, book->count, 1);
    CHECK(test, folderhold_kit_row_is(0, 1, BOTH, "lib"));
    CHECK_EQ_U64(test, folderhold_kit_meets(2, "lib/ds"), 1);
    CHECK_EQ_U64(test, folderhold_kit_take(2, FOLDERHOLD_RESERVED, "lib/ds").rc, FOLDERHOLD_HELD);
    CHECK_EQ_U64(test, folderhold_kit_free_kind(book, 1, FOLDERHOLD_RESERVED), 1);
    CHECK(test, folderhold_kit_unchanged());
    CHECK_EQ_U64(test, folderhold_kit_take(2, FOLDERHOLD_RESERVED, "lib/ds").rc, FOLDERHOLD_TAKEN);
}

static void t_freeing_the_expected_one_leaves_the_reserved_one(ctest_t *test) {
    folderhold *book = folderhold_kit_begin();
    (void)folderhold_kit_take(1, FOLDERHOLD_RESERVED, "lib");
    folderhold_kit_remember();
    CHECK_EQ_U64(test, folderhold_kit_take(1, FOLDERHOLD_EXPECTED, "lib").rc, FOLDERHOLD_TAKEN);
    CHECK_EQ_U64(test, folderhold_kit_free_kind(book, 1, FOLDERHOLD_EXPECTED), 1);
    CHECK(test, folderhold_kit_unchanged());
    CHECK_EQ_U64(test, folderhold_kit_meets(2, "lib"), 0);
}

static void t_one_kind_is_freed_of_one_owner_alone(ctest_t *test) {
    folderhold *book = folderhold_kit_begin();
    (void)folderhold_kit_take(1, FOLDERHOLD_RESERVED, "a");
    (void)folderhold_kit_take(1, FOLDERHOLD_EXPECTED, "b");
    (void)folderhold_kit_take(2, FOLDERHOLD_RESERVED, "c");
    CHECK_EQ_U64(test, folderhold_kit_free_kind(book, 1, FOLDERHOLD_RESERVED), 1);
    folderhold_kit_remember();
    CHECK_EQ_U64(test, book->count, 2);
    CHECK(test, folderhold_kit_row_is(0, 1, FOLDERHOLD_EXPECTED, "b"));
    CHECK(test, folderhold_kit_row_is(1, 2, FOLDERHOLD_RESERVED, "c"));
    CHECK_EQ_U64(test, folderhold_kit_free_kind(book, 1, FOLDERHOLD_RESERVED), 0);
    CHECK_EQ_U64(test, folderhold_kit_free_kind(book, 1, (folderhold_kind)0), 0);
    CHECK_EQ_U64(test, folderhold_kit_free_kind(book, 1, (folderhold_kind)BOTH), 0);
    CHECK(test, folderhold_kit_unchanged());
}

CTEST_SUITE("folderhold_free",
            {"free_gives_back_all_of_one_owner_and_nothing_else", t_free_gives_back_all_of_one_owner_and_nothing_else},
            {"a_freed_book_is_the_empty_book", t_a_freed_book_is_the_empty_book},
            {"reserved_and_expected_by_one_owner", t_reserved_and_expected_by_one_owner},
            {"freeing_the_expected_one_leaves_the_reserved_one", t_freeing_the_expected_one_leaves_the_reserved_one},
            {"one_kind_is_freed_of_one_owner_alone", t_one_kind_is_freed_of_one_owner_alone})
