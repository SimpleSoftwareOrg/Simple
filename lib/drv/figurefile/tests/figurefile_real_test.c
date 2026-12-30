#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/drv/figurefile/figurefile.h"

extern int symlink(const char *target, const char *path);
extern int mkfifo(const char *path, mode_t mode);
extern int utimensat(int dirfd, const char *path, const struct timespec times[2], int flags);

enum { REAL_AT_FDCWD = -100 };

static const int64_t real_access_s = 1700000000;
static const int64_t real_access_ns = 123456789;
static const int64_t real_modified_s = 1800000000;
static const int64_t real_modified_ns = 987654321;

static const figurefile_sys *const sys = &figurefile_sys_libc;
static char bytes[512];
static char folder[256];
static char target_path[512];
static char side_path[512];
static char link_path[512];
static char pipe_path[512];

static void make_paths(const char *label) {
    const char *base = getenv("TMPDIR");
    const char *root = base != NULL && base[0] == '/' ? base : "/tmp";
    (void)snprintf(folder, sizeof folder, "%s/figurefile_%s_%d", root, label, (int)getpid());
    (void)snprintf(target_path, sizeof target_path, "%s/table", folder);
    (void)snprintf(side_path, sizeof side_path, "%s/table.new", folder);
    (void)snprintf(link_path, sizeof link_path, "%s/link", folder);
    (void)snprintf(pipe_path, sizeof pipe_path, "%s/pipe", folder);
}

static bool write_text(const char *path, const char *text) {
    FILE *file = fopen(path, "we");
    bool wrote;
    if (file == NULL) return false;
    wrote = fputs(text, file) >= 0;
    return fclose(file) == 0 && wrote;
}

static void clean_all(void) {
    (void)unlink(link_path);
    (void)unlink(pipe_path);
    (void)unlink(side_path);
    (void)unlink(target_path);
    (void)rmdir(folder);
}

static void t_a_plain_file_is_seen_and_read(ctest_t *test) {
    figurefile_mark mark = {0};
    figurefile_reading reading = {.bytes = bytes, .capacity = sizeof bytes};
    struct timespec times[2] = {{.tv_sec = real_access_s, .tv_nsec = real_access_ns},
                                {.tv_sec = real_modified_s, .tv_nsec = real_modified_ns}};
    make_paths("plain");
    clean_all();
    CHECK(test, mkdir(folder, 0700) == 0 && write_text(target_path, "a\n1\n"));
    CHECK(test, utimensat(REAL_AT_FDCWD, target_path, times, 0) == 0);
    CHECK_EQ_I64(test, sys->see(NULL, target_path, &mark), 0);
    CHECK_EQ_U64(test, mark.size, 4u);
    CHECK_EQ_I64(test, mark.changed_s, real_modified_s);
    CHECK_EQ_I64(test, mark.changed_ns, real_modified_ns);
    CHECK(test, mark.plain);
    CHECK_EQ_I64(test, sys->read(NULL, target_path, &reading), 0);
    CHECK_EQ_U64(test, reading.length, 4u);
    CHECK(test, memcmp(bytes, "a\n1\n", 4u) == 0);
    CHECK_EQ_U64(test, reading.mark.size, mark.size);
    CHECK_EQ_U64(test, reading.mark.number, mark.number);
    CHECK_EQ_I64(test, reading.mark.changed_s, mark.changed_s);
    CHECK_EQ_I64(test, reading.mark.changed_ns, mark.changed_ns);
    CHECK(test, reading.mark.plain == mark.plain);
    clean_all();
}

static void t_a_link_and_a_folder_are_not_plain(ctest_t *test) {
    figurefile_mark mark = {0};
    figurefile_reading reading = {.bytes = bytes, .capacity = sizeof bytes};
    make_paths("special");
    clean_all();
    CHECK(test, mkdir(folder, 0700) == 0 && write_text(target_path, "a\n1\n"));
    CHECK(test, symlink(target_path, link_path) == 0);
    CHECK_EQ_I64(test, sys->see(NULL, link_path, &mark), 0);
    CHECK(test, !mark.plain);
    CHECK_EQ_I64(test, sys->read(NULL, link_path, &reading), -ELOOP);
    CHECK_EQ_I64(test, sys->see(NULL, folder, &mark), 0);
    CHECK(test, !mark.plain);
    CHECK_EQ_I64(test, sys->read(NULL, folder, &reading), -EISDIR);
    clean_all();
}

static void t_a_pipe_does_not_hold_the_loop(ctest_t *test) {
    figurefile_mark mark = {0};
    figurefile_reading reading = {.bytes = bytes, .capacity = sizeof bytes};
    make_paths("pipe");
    clean_all();
    CHECK(test, mkdir(folder, 0700) == 0 && mkfifo(pipe_path, 0600) == 0);
    CHECK_EQ_I64(test, sys->see(NULL, pipe_path, &mark), 0);
    CHECK(test, !mark.plain);
    CHECK_EQ_I64(test, sys->read(NULL, pipe_path, &reading), 0);
    CHECK_EQ_U64(test, reading.length, 0u);
    CHECK(test, !reading.mark.plain);
    clean_all();
}

static void t_nothing_there(ctest_t *test) {
    figurefile_mark mark = {0};
    figurefile_reading reading = {.bytes = bytes, .capacity = sizeof bytes};
    make_paths("missing");
    clean_all();
    CHECK_EQ_I64(test, sys->see(NULL, target_path, &mark), -ENOENT);
    CHECK_EQ_I64(test, sys->read(NULL, target_path, &reading), -ENOENT);
}

static void t_a_moved_file_has_another_number(ctest_t *test) {
    figurefile_mark first = {0};
    figurefile_mark second = {0};
    make_paths("moved");
    clean_all();
    CHECK(test, mkdir(folder, 0700) == 0 && write_text(target_path, "a\n1\n"));
    CHECK_EQ_I64(test, sys->see(NULL, target_path, &first), 0);
    CHECK(test, write_text(side_path, "a\n2\n") && rename(side_path, target_path) == 0);
    CHECK_EQ_I64(test, sys->see(NULL, target_path, &second), 0);
    CHECK(test, first.number != second.number);
    clean_all();
}

static void t_no_file_stays_open(ctest_t *test) {
    figurefile_reading reading = {.bytes = bytes, .capacity = sizeof bytes};
    int before = dup(0);
    int after;
    (void)close(before);
    make_paths("fds");
    clean_all();
    CHECK(test, mkdir(folder, 0700) == 0 && write_text(target_path, "a\n1\n"));
    CHECK_EQ_I64(test, sys->read(NULL, target_path, &reading), 0);
    CHECK_EQ_I64(test, sys->read(NULL, folder, &reading), -EISDIR);
    CHECK_EQ_I64(test, sys->read(NULL, side_path, &reading), -ENOENT);
    after = dup(0);
    CHECK_EQ_I64(test, after, before);
    (void)close(after);
    clean_all();
}

CTEST_SUITE("figurefile_real",
            {"a_plain_file_is_seen_and_read", t_a_plain_file_is_seen_and_read},
            {"a_link_and_a_folder_are_not_plain", t_a_link_and_a_folder_are_not_plain},
            {"a_pipe_does_not_hold_the_loop", t_a_pipe_does_not_hold_the_loop},
            {"nothing_there", t_nothing_there},
            {"a_moved_file_has_another_number", t_a_moved_file_has_another_number},
            {"no_file_stays_open", t_no_file_stays_open})
