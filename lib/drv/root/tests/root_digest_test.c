#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/drv/root/src/root_production.h"

enum { PATH_BYTES = 512, MANY = 40000 };

static char path[PATH_BYTES];

static bool file_made(const char *text, uint32_t times) {
    const char *directory = getenv("TMPDIR");
    int len = snprintf(path, sizeof path, "%s/digest-XXXXXX", directory == NULL ? "/tmp" : directory);
    int file = len > 0 && len < PATH_BYTES ? mkstemp(path) : -1;
    core_str_t part = core_str_from_cstr(text);
    bool good = file >= 0;
    for (uint32_t time = 0; good && time < times; time++) good = write(file, part.ptr, part.len) == (ssize_t)part.len;
    return file >= 0 && close(file) == 0 && good;
}

static bool digest_is(const char *wanted) {
    char digits[ROOT_DIGITS];
    core_str_t found = root_file_digest(path, digits);
    return unlink(path) == 0 && core_str_eq(found, core_str_from_cstr(wanted));
}

static void t_the_first_twelve_digits_of_a_file(ctest_t *test) {
    CHECK(test, file_made("abc", 1) && digest_is("ba7816bf8f01"));
    CHECK(test, file_made("abc", 0) && digest_is("e3b0c44298fc"));
    CHECK(test, file_made("abcdefgh", MANY) && digest_is("85292f2ed069"));
}

static void t_a_file_that_cannot_be_read_has_none(ctest_t *test) {
    char digits[ROOT_DIGITS];
    CHECK_EQ_U64(test, root_file_digest("/proc/no-such-program", digits).len, 0);
    CHECK_EQ_U64(test, root_file_digest("/proc", digits).len, 0);
}

CTEST_SUITE("root_digest", {"the_first_twelve_digits_of_a_file", t_the_first_twelve_digits_of_a_file},
            {"a_file_that_cannot_be_read_has_none", t_a_file_that_cannot_be_read_has_none})
