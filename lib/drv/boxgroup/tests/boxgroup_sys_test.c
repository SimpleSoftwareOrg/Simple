#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/drv/boxgroup/boxgroup.h"

enum { PATHS = 5, ROOM = 512 };

static const boxgroup_sys *const sys = &boxgroup_sys_libc;
static char paths[PATHS][ROOM];
static char bytes[ROOM];

static void name_paths(void) {
    static const char *const ends[PATHS] = {"", "/inner", "/file", "/none", "/none/inner"};
    const char *base = getenv("TMPDIR");
    for (size_t place = 0; place < PATHS; place++) {
        (void)snprintf(paths[place], ROOM, "%s/boxgroup_%d%s", base != NULL && base[0] == '/' ? base : "/tmp", (int)getpid(), ends[place]);
    }
}

static bool make_file(const char *path) {
    FILE *file = fopen(path, "we");
    return file != NULL && fclose(file) == 0;
}

static void t_folders_are_made_listed_and_removed(ctest_t *test) {
    name_paths();
    CHECK_EQ_I64(test, sys->make(NULL, paths[0]), 0);
    CHECK_EQ_I64(test, sys->make(NULL, paths[0]), -EEXIST);
    CHECK_EQ_I64(test, sys->make(NULL, paths[4]), -ENOENT);
    CHECK(test, make_file(paths[2]));
    CHECK_EQ_I64(test, sys->list(NULL, paths[0], bytes, sizeof bytes), 0);
    CHECK_EQ_I64(test, sys->make(NULL, paths[1]), 0);
    CHECK_EQ_I64(test, sys->list(NULL, paths[0], bytes, sizeof bytes), 5);
    CHECK_EQ_STR(test, bytes, "inner");
    CHECK_EQ_I64(test, sys->list(NULL, paths[0], bytes, 6), 5);
    CHECK_EQ_I64(test, sys->list(NULL, paths[0], bytes, 5), -ENAMETOOLONG);
    CHECK_EQ_I64(test, sys->list(NULL, paths[3], bytes, sizeof bytes), -ENOENT);
    CHECK_EQ_I64(test, sys->remove(NULL, paths[0]), -ENOTEMPTY);
    CHECK_EQ_I64(test, sys->remove(NULL, paths[1]), 0);
    CHECK_EQ_I64(test, sys->remove(NULL, paths[1]), -ENOENT);
    CHECK_EQ_I64(test, unlink(paths[2]), 0);
    CHECK_EQ_I64(test, sys->remove(NULL, paths[0]), 0);
}

static void t_files_are_written_and_read_but_never_made(ctest_t *test) {
    struct stat info;
    name_paths();
    CHECK_EQ_I64(test, sys->make(NULL, paths[0]), 0);
    CHECK_EQ_I64(test, sys->write(NULL, paths[2], core_str_from_cstr("max 7")), -ENOENT);
    CHECK_EQ_I64(test, stat(paths[2], &info), -1);
    CHECK_EQ_I64(test, sys->read(NULL, paths[2], bytes, sizeof bytes), -ENOENT);
    CHECK(test, make_file(paths[2]));
    CHECK_EQ_I64(test, sys->write(NULL, paths[2], core_str_from_cstr("max 7")), 5);
    CHECK_EQ_I64(test, sys->read(NULL, paths[2], bytes, sizeof bytes), 5);
    CHECK(test, memcmp(bytes, "max 7", 5) == 0);
    CHECK_EQ_I64(test, sys->read(NULL, paths[2], bytes, 2), 2);
    CHECK_EQ_I64(test, sys->read(NULL, paths[0], bytes, sizeof bytes), -EISDIR);
    CHECK_EQ_I64(test, unlink(paths[2]), 0);
    CHECK_EQ_I64(test, sys->remove(NULL, paths[0]), 0);
}

static void t_no_file_stays_open(ctest_t *test) {
    int before = dup(0);
    int after;
    (void)close(before);
    name_paths();
    CHECK_EQ_I64(test, sys->make(NULL, paths[0]), 0);
    CHECK(test, make_file(paths[2]));
    CHECK_EQ_I64(test, sys->write(NULL, paths[2], core_str_from_cstr("1")), 1);
    CHECK_EQ_I64(test, sys->read(NULL, paths[2], bytes, sizeof bytes), 1);
    CHECK_EQ_I64(test, sys->list(NULL, paths[0], bytes, sizeof bytes), 0);
    after = dup(0);
    CHECK_EQ_I64(test, after, before);
    (void)close(after);
    CHECK_EQ_I64(test, unlink(paths[2]), 0);
    CHECK_EQ_I64(test, sys->remove(NULL, paths[0]), 0);
}

CTEST_SUITE("boxgroup_sys",
            {"folders_are_made_listed_and_removed", t_folders_are_made_listed_and_removed},
            {"files_are_written_and_read_but_never_made", t_files_are_written_and_read_but_never_made},
            {"no_file_stays_open", t_no_file_stays_open})
