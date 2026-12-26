#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/drv/boxuse/boxuse.h"

enum { ROOM = 512, SMALL = 8, PAGE = 4096 };

static const boxuse_sys *const sys = &boxuse_sys_libc;
static char bytes[ROOM];
static char path[ROOM];
static boxuse use;

static bool make_file(const char *text) {
    const char *base = getenv("TMPDIR");
    FILE *file;
    bool written;
    (void)snprintf(path, sizeof path, "%s/boxuse_%d", base != NULL && base[0] == '/' ? base : "/tmp", (int)getpid());
    file = fopen(path, "we");
    if (file == NULL) {
        return false;
    }
    written = fputs(text, file) >= 0;
    return fclose(file) == 0 && written;
}

static void t_a_file_is_read_to_its_end_or_to_the_room(ctest_t *test) {
    CHECK(test, make_file("max 1234\n"));
    CHECK_EQ_I64(test, sys->read(NULL, path, bytes, sizeof bytes), 9);
    CHECK(test, memcmp(bytes, "max 1234\n", 9) == 0);
    CHECK_EQ_I64(test, sys->read(NULL, path, bytes, SMALL), SMALL);
    CHECK_EQ_I64(test, unlink(path), 0);
    CHECK_EQ_I64(test, sys->read(NULL, path, bytes, sizeof bytes), -ENOENT);
    CHECK_EQ_I64(test, sys->read(NULL, "/", bytes, sizeof bytes), -EISDIR);
}

static void t_a_file_that_comes_in_parts_is_read_whole(ctest_t *test) {
    int64_t got = sys->read(NULL, "/proc/self/smaps", use.text, sizeof use.text);
    CHECK(test, got > PAGE);
}

static void t_no_file_stays_open(ctest_t *test) {
    int before = dup(0);
    int after;
    (void)close(before);
    CHECK(test, make_file("1\n"));
    CHECK_EQ_I64(test, sys->read(NULL, path, bytes, sizeof bytes), 2);
    CHECK_EQ_I64(test, sys->read(NULL, "/", bytes, sizeof bytes), -EISDIR);
    after = dup(0);
    CHECK_EQ_I64(test, after, before);
    (void)close(after);
    CHECK_EQ_I64(test, unlink(path), 0);
}

static void t_the_loopback_card_of_this_kernel_is_read(ctest_t *test) {
    const boxuse_config config = {sys, NULL, {NULL, 0}, core_str_from_cstr("/proc/self/net/dev"), core_str_from_cstr("lo")};
    boxuse_figures figures;
    CHECK(test, boxuse_begin(&use, &config));
    boxuse_report(&use, 5, 0, &figures);
    CHECK_EQ_U64(test, figures.known, BOXUSE_RUN | BOXUSE_SPACE | BOXUSE_NETWORK);
}

CTEST_SUITE("boxuse_sys",
            {"a_file_is_read_to_its_end_or_to_the_room", t_a_file_is_read_to_its_end_or_to_the_room},
            {"a_file_that_comes_in_parts_is_read_whole", t_a_file_that_comes_in_parts_is_read_whole},
            {"no_file_stays_open", t_no_file_stays_open},
            {"the_loopback_card_of_this_kernel_is_read", t_the_loopback_card_of_this_kernel_is_read})
