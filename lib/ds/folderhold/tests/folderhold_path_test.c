#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/folderhold/folderhold.h"
#include "lib/ds/folderhold/tests/folderhold_kit.h"

enum { OWNER = 8, LONGER = FOLDERHOLD_PATH_BYTES + 1 };

static folderhold_answer take_bytes(folderhold *book, const char *bytes, size_t length) {
    core_str_t path = {bytes, length};
    return folderhold_take(book, &(folderhold_wish){.owner = OWNER, .paths = &path, .count = 1, .kind = FOLDERHOLD_EXPECTED});
}

static void check_refused(ctest_t *test, const char *bytes, size_t length) {
    folderhold *book = folderhold_kit_begin();
    folderhold_answer answer;
    folderhold_kit_remember();
    answer = take_bytes(book, bytes, length);
    CHECK_EQ_U64(test, answer.rc, FOLDERHOLD_BAD_PATH);
    CHECK_EQ_U64(test, answer.index, 0);
    CHECK(test, folderhold_kit_unchanged());
}

static void t_an_empty_path_is_refused(ctest_t *test) {
    check_refused(test, "", 0);
    check_refused(test, NULL, 0);
    check_refused(test, NULL, 3);
}

static void t_a_slash_in_front_is_refused(ctest_t *test) {
    check_refused(test, "/lib", 4);
    check_refused(test, "/", 1);
}

static void t_a_slash_at_the_end_is_refused(ctest_t *test) {
    check_refused(test, "lib/", 4);
}

static void t_an_empty_part_is_refused(ctest_t *test) {
    check_refused(test, "lib//ds", 7);
}

static void t_a_way_up_is_refused(ctest_t *test) {
    check_refused(test, "..", 2);
    check_refused(test, "../lib", 6);
    check_refused(test, "lib/..", 6);
    check_refused(test, "lib/../ds", 9);
}

static void t_a_part_that_stays_is_refused(ctest_t *test) {
    check_refused(test, ".", 1);
    check_refused(test, "./lib", 5);
    check_refused(test, "lib/./ds", 8);
    check_refused(test, "lib/.", 5);
}

static void t_a_control_sign_is_refused(ctest_t *test) {
    check_refused(test, "lib\nx", 5);
    check_refused(test, "a\0b", 3);
    check_refused(test, "\x1f", 1);
}

static void t_a_path_of_129_bytes_is_refused(ctest_t *test) {
    char bytes[LONGER];
    memset(bytes, 'x', sizeof bytes);
    check_refused(test, bytes, sizeof bytes);
}

static void t_each_sound_path_is_taken(ctest_t *test) {
    static const char *const paths[] = {"a", "...", ".git", "a..b", "..a", "a.", "a b", "\xc3\xa4", "lib/.x/y.c"};
    for (uint32_t index = 0; index < sizeof paths / sizeof paths[0]; index++) {
        (void)folderhold_kit_begin();
        CHECK_EQ_U64(test, folderhold_kit_take(OWNER, FOLDERHOLD_RESERVED, paths[index]).rc, FOLDERHOLD_TAKEN);
        CHECK(test, folderhold_kit_row_is(0, OWNER, FOLDERHOLD_RESERVED, paths[index]));
    }
}

static void t_a_path_of_128_bytes_is_taken(ctest_t *test) {
    folderhold *book = folderhold_kit_begin();
    char bytes[FOLDERHOLD_PATH_BYTES];
    memset(bytes, 'x', sizeof bytes);
    CHECK_EQ_U64(test, take_bytes(book, bytes, sizeof bytes).rc, FOLDERHOLD_TAKEN);
    CHECK_EQ_MEM(test, book->rows[0].path, book->rows[0].length, bytes, sizeof bytes);
}

static void t_the_bad_path_is_named(ctest_t *test) {
    static const char *const paths[] = {"a", "b", "c/", "/d"};
    const folderhold *book = folderhold_kit_begin();
    folderhold_answer answer = folderhold_kit_list(OWNER, FOLDERHOLD_RESERVED, paths, 4);
    CHECK_EQ_U64(test, answer.rc, FOLDERHOLD_BAD_PATH);
    CHECK_EQ_U64(test, answer.index, 2);
    CHECK_EQ_U64(test, book->count, 0);
}

CTEST_SUITE("folderhold_path",
            {"an_empty_path_is_refused", t_an_empty_path_is_refused},
            {"a_slash_in_front_is_refused", t_a_slash_in_front_is_refused},
            {"a_slash_at_the_end_is_refused", t_a_slash_at_the_end_is_refused},
            {"an_empty_part_is_refused", t_an_empty_part_is_refused},
            {"a_way_up_is_refused", t_a_way_up_is_refused},
            {"a_part_that_stays_is_refused", t_a_part_that_stays_is_refused},
            {"a_control_sign_is_refused", t_a_control_sign_is_refused},
            {"a_path_of_129_bytes_is_refused", t_a_path_of_129_bytes_is_refused},
            {"each_sound_path_is_taken", t_each_sound_path_is_taken},
            {"a_path_of_128_bytes_is_taken", t_a_path_of_128_bytes_is_taken},
            {"the_bad_path_is_named", t_the_bad_path_is_named})
