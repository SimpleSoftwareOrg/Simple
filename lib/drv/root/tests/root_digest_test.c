#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/src/root_production.h"

enum { PATH_BYTES = 512, MANY = 40000 };

static char path[PATH_BYTES];
static root_digest digest;

static bool file_made(const char *text, uint32_t times) {
    const char *directory = getenv("TMPDIR");
    int len = snprintf(path, sizeof path, "%s/root-digest", directory == NULL ? "." : directory);
    FILE *file = len > 0 && len < PATH_BYTES ? fopen(path, "wbx") : NULL;
    bool good = file != NULL;
    for (uint32_t time = 0; good && time < times; time++) good = fputs(text, file) >= 0;
    return file != NULL && fclose(file) == 0 && good;
}

static void digest_fresh(const char *name) {
    memset(&digest, 0, sizeof digest);
    root_digest_open(&digest, name);
}

static core_str_t digest_read(uint32_t *turns) {
    core_str_t digits = {NULL, 0};
    *turns = 1;
    while (!root_digest_read_on(&digest, &digits)) *turns += 1u;
    return digits;
}

static bool digest_is(const char *wanted, uint32_t turns) {
    uint32_t taken;
    digest_fresh(path);
    core_str_t found = digest_read(&taken);
    return remove(path) == 0 && taken == turns && core_str_eq(found, core_str_from_cstr(wanted));
}

static void t_the_first_twelve_digits_of_a_file(ctest_t *test) {
    CHECK(test, file_made("abc", 1) && digest_is("ba7816bf8f01", 2));
    CHECK(test, file_made("abc", 0) && digest_is("e3b0c44298fc", 1));
    CHECK(test, file_made("abcdefgh", MANY) && digest_is("85292f2ed069", 6));
}

static void t_a_file_that_cannot_be_read_has_none(ctest_t *test) {
    uint32_t turns;
    digest_fresh("/proc/no-such-program");
    CHECK_EQ_U64(test, digest_read(&turns).len, 0);
    digest_fresh("/proc");
    CHECK_EQ_U64(test, digest_read(&turns).len, 0);
    CHECK(test, turns == 1 && root_digest_read_on(&digest, &(core_str_t){NULL, 0}));
}

static void t_the_file_that_was_opened_counts_not_the_one_that_took_its_place(ctest_t *test) {
    uint32_t turns;
    CHECK(test, file_made("abc", 1));
    digest_fresh(path);
    CHECK(test, remove(path) == 0 && file_made("another", 1));
    CHECK(test, core_str_eq(digest_read(&turns), core_str_from_cstr("ba7816bf8f01")));
    CHECK(test, core_str_eq(digest_read(&turns), core_str_from_cstr("ba7816bf8f01")) && turns == 1);
    CHECK_EQ_I64(test, remove(path), 0);
}

static void t_a_second_open_changes_nothing(ctest_t *test) {
    core_str_t digits;
    CHECK(test, file_made("abc", 1));
    digest_fresh(path);
    CHECK(test, !root_digest_read_on(&digest, &digits) && digits.len == 0);
    root_digest_open(&digest, "/proc/no-such-program");
    CHECK(test, root_digest_read_on(&digest, &digits) && core_str_eq(digits, core_str_from_cstr("ba7816bf8f01")));
    root_digest_open(&digest, path);
    CHECK(test, root_digest_read_on(&digest, &digits) && core_str_eq(digits, core_str_from_cstr("ba7816bf8f01")));
    CHECK_EQ_I64(test, remove(path), 0);
}

CTEST_SUITE("root_digest", {"the_first_twelve_digits_of_a_file", t_the_first_twelve_digits_of_a_file},
            {"a_file_that_cannot_be_read_has_none", t_a_file_that_cannot_be_read_has_none},
            {"the_file_that_was_opened_counts_not_the_one_that_took_its_place", t_the_file_that_was_opened_counts_not_the_one_that_took_its_place},
            {"a_second_open_changes_nothing", t_a_second_open_changes_nothing})
