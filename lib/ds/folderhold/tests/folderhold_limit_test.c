#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/folderhold/folderhold.h"
#include "lib/ds/folderhold/tests/folderhold_kit.h"

enum { NEWCOMER = 600, LATER = 601 };

static void check_refused(ctest_t *test, folderhold_answer answer, folderhold_rc wanted) {
    CHECK_EQ_U64(test, answer.rc, wanted);
    CHECK_EQ_U64(test, answer.owner, 0);
    CHECK_EQ_U64(test, answer.path.len, 0);
    CHECK(test, folderhold_kit_unchanged());
}

static void t_a_wish_without_shape_is_refused(ctest_t *test) {
    (void)folderhold_kit_begin();
    folderhold_kit_remember();
    check_refused(test, folderhold_kit_take(0, FOLDERHOLD_RESERVED, "a"), FOLDERHOLD_NO_OWNER);
    check_refused(test, folderhold_kit_take(1, (folderhold_kind)0, "a"), FOLDERHOLD_UNKNOWN_KIND);
    check_refused(test, folderhold_kit_take(1, (folderhold_kind)3, "a"), FOLDERHOLD_UNKNOWN_KIND);
    check_refused(test, folderhold_kit_many(1, FOLDERHOLD_RESERVED, "a", 0), FOLDERHOLD_BAD_COUNT);
    check_refused(test, folderhold_kit_many(1, FOLDERHOLD_RESERVED, "a", FOLDERHOLD_PATHS_MOST + 1), FOLDERHOLD_BAD_COUNT);
    CHECK_EQ_U64(test, folderhold_kit_many(1, FOLDERHOLD_RESERVED, "a", FOLDERHOLD_PATHS_MOST).rc, FOLDERHOLD_TAKEN);
}

static void t_the_first_fault_counts(ctest_t *test) {
    static const char *const held_and_bad[] = {"held", "a//b"};
    (void)folderhold_kit_begin();
    (void)folderhold_kit_take(1, FOLDERHOLD_RESERVED, "held");
    folderhold_kit_remember();
    check_refused(test, folderhold_kit_list(0, (folderhold_kind)0, held_and_bad, 0), FOLDERHOLD_NO_OWNER);
    check_refused(test, folderhold_kit_list(2, (folderhold_kind)0, held_and_bad, 0), FOLDERHOLD_UNKNOWN_KIND);
    check_refused(test, folderhold_kit_many(2, FOLDERHOLD_RESERVED, "a/", FOLDERHOLD_PATHS_MOST + 1), FOLDERHOLD_BAD_COUNT);
    check_refused(test, folderhold_kit_list(2, FOLDERHOLD_RESERVED, held_and_bad, 2), FOLDERHOLD_BAD_PATH);
}

static void t_a_book_holds_16384_rows(ctest_t *test) {
    static const char *const one_new[] = {"o003/p00", "o003/new"};
    const folderhold *book = folderhold_kit_filled();
    folderhold_kit_remember();
    CHECK_EQ_U64(test, book->count, FOLDERHOLD_ROWS);
    CHECK_EQ_U64(test, folderhold_kit_many(3, FOLDERHOLD_RESERVED, "o003", FOLDERHOLD_PATHS_MOST).rc, FOLDERHOLD_TAKEN);
    CHECK(test, folderhold_kit_unchanged());
    check_refused(test, folderhold_kit_list(3, FOLDERHOLD_RESERVED, one_new, 2), FOLDERHOLD_FULL);
}

static void t_a_full_book_is_not_free(ctest_t *test) {
    folderhold *book = folderhold_kit_filled();
    folderhold_kit_remember();
    check_refused(test, folderhold_kit_take(NEWCOMER, FOLDERHOLD_RESERVED, "new"), FOLDERHOLD_FULL);
    check_refused(test, folderhold_kit_take(NEWCOMER, FOLDERHOLD_EXPECTED, "new"), FOLDERHOLD_FULL);
    CHECK_EQ_U64(test, folderhold_kit_take(NEWCOMER, FOLDERHOLD_RESERVED, "o005").rc, FOLDERHOLD_HELD);
    CHECK(test, folderhold_kit_unchanged());
    folderhold_free(book, 3);
    CHECK_EQ_U64(test, folderhold_kit_take(NEWCOMER, FOLDERHOLD_RESERVED, "new").rc, FOLDERHOLD_TAKEN);
}

static void t_what_is_expected_can_be_reserved_in_a_full_book(ctest_t *test) {
    folderhold *book = folderhold_kit_filled();
    folderhold_free(book, 3);
    (void)folderhold_kit_many(NEWCOMER, FOLDERHOLD_EXPECTED, "new", FOLDERHOLD_PATHS_MOST);
    CHECK_EQ_U64(test, book->count, FOLDERHOLD_ROWS);
    CHECK_EQ_U64(test, folderhold_kit_many(NEWCOMER, FOLDERHOLD_RESERVED, "new", FOLDERHOLD_PATHS_MOST).rc, FOLDERHOLD_TAKEN);
    CHECK_EQ_U64(test, book->count, FOLDERHOLD_ROWS);
}

static void t_the_last_rows_are_counted_exactly(ctest_t *test) {
    static const char *const two[] = {"m1", "m2"};
    static const char *const twice[] = {"m1", "m1"};
    folderhold *book = folderhold_kit_filled();
    CHECK_EQ_U64(test, folderhold_kit_free(book, 3), FOLDERHOLD_PATHS_MOST);
    CHECK_EQ_U64(test, folderhold_kit_many(NEWCOMER, FOLDERHOLD_RESERVED, "new", FOLDERHOLD_PATHS_MOST - 1).rc, FOLDERHOLD_TAKEN);
    CHECK_EQ_U64(test, book->count, FOLDERHOLD_ROWS - 1);
    folderhold_kit_remember();
    check_refused(test, folderhold_kit_list(LATER, FOLDERHOLD_RESERVED, two, 2), FOLDERHOLD_FULL);
    CHECK_EQ_U64(test, folderhold_kit_list(LATER, FOLDERHOLD_RESERVED, twice, 2).rc, FOLDERHOLD_TAKEN);
    CHECK_EQ_U64(test, book->count, FOLDERHOLD_ROWS);
}

CTEST_SUITE("folderhold_limit",
            {"a_wish_without_shape_is_refused", t_a_wish_without_shape_is_refused},
            {"the_first_fault_counts", t_the_first_fault_counts},
            {"a_book_holds_16384_rows", t_a_book_holds_16384_rows},
            {"a_full_book_is_not_free", t_a_full_book_is_not_free},
            {"what_is_expected_can_be_reserved_in_a_full_book", t_what_is_expected_can_be_reserved_in_a_full_book},
            {"the_last_rows_are_counted_exactly", t_the_last_rows_are_counted_exactly})
