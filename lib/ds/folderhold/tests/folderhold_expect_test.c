#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/folderhold/folderhold.h"
#include "lib/ds/folderhold/tests/folderhold_kit.h"

static void begin_expected(void) {
    (void)folderhold_kit_begin();
    (void)folderhold_kit_take(1, FOLDERHOLD_EXPECTED, "lib/ds/a");
    (void)folderhold_kit_take(2, FOLDERHOLD_EXPECTED, "lib");
    (void)folderhold_kit_take(1, FOLDERHOLD_EXPECTED, "lib/ds/b");
    (void)folderhold_kit_take(3, FOLDERHOLD_EXPECTED, "lib/dsx");
    (void)folderhold_kit_take(4, FOLDERHOLD_EXPECTED, "tools");
    (void)folderhold_kit_take(5, FOLDERHOLD_RESERVED, "lib/ds/c");
}

static void t_expected_folders_refuse_nothing_and_are_counted(ctest_t *test) {
    begin_expected();
    CHECK_EQ_U64(test, folderhold_kit_meets(9, "lib/ds"), 2);
    CHECK_EQ_U64(test, folderhold_kit_meets(1, "lib/ds"), 1);
    CHECK_EQ_U64(test, folderhold_kit_meets(2, "lib"), 2);
    CHECK_EQ_U64(test, folderhold_kit_meets(9, "lib/ds/a/src"), 2);
    CHECK_EQ_U64(test, folderhold_kit_meets(9, "lib/ds/c"), 1);
    CHECK_EQ_U64(test, folderhold_kit_meets(9, "apps"), 0);
    CHECK_EQ_U64(test, folderhold_kit_take(9, FOLDERHOLD_RESERVED, "lib/ds/a").rc, FOLDERHOLD_TAKEN);
}

static void t_two_owners_expect_the_same_folder(ctest_t *test) {
    folderhold *book = folderhold_kit_begin();
    (void)folderhold_kit_take(1, FOLDERHOLD_EXPECTED, "lib");
    (void)folderhold_kit_take(2, FOLDERHOLD_EXPECTED, "lib");
    CHECK_EQ_U64(test, book->count, 2);
    CHECK_EQ_U64(test, folderhold_kit_meets(9, "lib"), 2);
    folderhold_free(book, 1);
    CHECK_EQ_U64(test, folderhold_kit_meets(9, "lib"), 1);
    CHECK(test, folderhold_kit_row_is(0, 2, FOLDERHOLD_EXPECTED, "lib"));
}

static void t_a_path_that_is_not_sound_meets_nobody(ctest_t *test) {
    begin_expected();
    CHECK_EQ_U64(test, folderhold_kit_meets(9, "lib/ds/"), 0);
    CHECK_EQ_U64(test, folderhold_kit_meets(9, "lib/.."), 0);
    CHECK_EQ_U64(test, folderhold_kit_meets(9, NULL), 0);
}

static void t_an_expectation_is_never_refused_for_a_folder(ctest_t *test) {
    begin_expected();
    CHECK_EQ_U64(test, folderhold_kit_take(6, FOLDERHOLD_EXPECTED, "lib/ds/c/src").rc, FOLDERHOLD_TAKEN);
    CHECK_EQ_U64(test, folderhold_kit_take(6, FOLDERHOLD_EXPECTED, "lib/ds/c").rc, FOLDERHOLD_TAKEN);
}

CTEST_SUITE("folderhold_expect",
            {"expected_folders_refuse_nothing_and_are_counted", t_expected_folders_refuse_nothing_and_are_counted},
            {"two_owners_expect_the_same_folder", t_two_owners_expect_the_same_folder},
            {"a_path_that_is_not_sound_meets_nobody", t_a_path_that_is_not_sound_meets_nobody},
            {"an_expectation_is_never_refused_for_a_folder", t_an_expectation_is_never_refused_for_a_folder})
