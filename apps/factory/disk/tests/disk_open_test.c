#include <fcntl.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "apps/factory/disk/disk_open.h"
#include "apps/factory/disk/disk_walk.h"
#include "ctest/ctest.h"

enum { OPEN_PATH_MAX = 256, OPEN_AT_FDCWD = -100, OPEN_AT_NOFOLLOW = 0x100, OPEN_SECOND = 1700000000, OPEN_NO_FD = -7 };

extern char *mkdtemp(char *template_name);
extern int lstat(const char *path, struct stat *buf);
extern int symlink(const char *target, const char *path);
extern int utimensat(int dir_fd, const char *path, const struct timespec times[2], int flags);

static disk_walk_room_t open_room;
static char open_root[OPEN_PATH_MAX], open_path[OPEN_PATH_MAX];
static struct stat open_seen;
static disk_child_t open_child;

static const char *open_at(const char *name) {
    int wrote = snprintf(open_path, sizeof open_path, "%s/%s", open_root, name);
    return wrote > 0 && (size_t)wrote < sizeof open_path ? open_path : "";
}

static bool open_start(void) {
    const char *base = getenv("TMPDIR");
    int wrote = snprintf(open_root, sizeof open_root, "%s/disk-open-XXXXXX", base != NULL ? base : "/tmp");
    return wrote > 0 && mkdtemp(open_root) != NULL && mkdir(open_at("seen"), (mode_t)0700) == 0 &&
           mkdir(open_at("other"), (mode_t)0700) == 0 && lstat(open_at("seen"), &open_seen) == 0;
}

static void open_finish(void) {
    (void)rmdir(open_at("seen"));
    (void)rmdir(open_at("other"));
    (void)unlink(open_at("link"));
    (void)unlink(open_at("file"));
    (void)rmdir(open_root);
}

static bool open_touch(const char *name, long nanos) {
    const struct timespec times[2] = {{OPEN_SECOND, nanos}, {OPEN_SECOND, nanos}};
    return utimensat(OPEN_AT_FDCWD, name, times, OPEN_AT_NOFOLLOW) == 0;
}

static bool open_make_file(const char *name) {
    int descriptor = open(open_at(name), O_WRONLY | O_CREAT | O_EXCL, (mode_t)0600);
    return descriptor >= 0 && close(descriptor) == 0;
}

static disk_open_t open_try(const char *name) {
    open_child.descriptor = OPEN_NO_FD;
    return disk_open_child(OPEN_AT_FDCWD, open_at(name), &open_seen, &open_child);
}

static void t_open_same_folder(ctest_t *test) {
    CHECK(test, open_start());
    CHECK_EQ_U64(test, open_try("seen"), DISK_OPEN_DONE);
    CHECK(test, open_child.descriptor >= 0 && close(open_child.descriptor) == 0);
    CHECK_EQ_U64(test, open_child.facts.st_ino, open_seen.st_ino);
    open_finish();
}

static void t_open_something_else_stands_there(ctest_t *test) {
    CHECK(test, open_start());
    CHECK(test, symlink(open_root, open_at("link")) == 0);
    CHECK(test, open_make_file("file"));
    CHECK_EQ_U64(test, open_try("other"), DISK_OPEN_REPLACED);
    CHECK(test, fcntl(open_child.descriptor, F_GETFD) == -1);
    CHECK_EQ_U64(test, open_try("link"), DISK_OPEN_REPLACED);
    CHECK_EQ_U64(test, open_try("file"), DISK_OPEN_REPLACED);
    open_finish();
}

static void t_open_gone_or_closed(ctest_t *test) {
    CHECK(test, open_start());
    CHECK_EQ_U64(test, open_try("nothing"), DISK_OPEN_GONE);
    CHECK(test, chmod(open_at("seen"), (mode_t)0000) == 0);
    disk_open_t outcome = open_try("seen");
    if (outcome == DISK_OPEN_DONE) {
        CHECK(test, geteuid() == 0 && close(open_child.descriptor) == 0);
    } else {
        CHECK_EQ_U64(test, outcome, DISK_OPEN_CLOSED);
    }
    CHECK(test, chmod(open_at("seen"), (mode_t)0700) == 0);
    open_finish();
}

static void t_open_only_a_gap_is_marked(ctest_t *test) {
    CHECK(test, !disk_open_is_gap(DISK_OPEN_DONE));
    CHECK(test, !disk_open_is_gap(DISK_OPEN_GONE));
    CHECK(test, disk_open_is_gap(DISK_OPEN_CLOSED));
    CHECK(test, disk_open_is_gap(DISK_OPEN_REPLACED));
}

static void t_open_newest_has_microseconds(ctest_t *test) {
    disk_result_t result;
    disk_walk_cfg_t cfg = {&open_room, &disk_walk_sys_real, NULL, 60000u};
    CHECK(test, open_start());
    CHECK(test, open_make_file("file"));
    CHECK(test, open_touch(open_at("file"), 123457999L));
    CHECK(test, open_touch(open_at("seen"), 123456999L));
    CHECK(test, open_touch(open_at("other"), 0L));
    CHECK(test, open_touch(open_root, 0L));
    disk_walk_measure(&cfg, open_root, &result);
    CHECK_EQ_U64(test, result.state, DISK_WHOLE);
    CHECK_EQ_I64(test, result.newest_us, (int64_t)OPEN_SECOND * 1000000 + 123457);
    open_finish();
}

CTEST_SUITE("disk_open",
            {"same_folder", t_open_same_folder},
            {"something_else_stands_there", t_open_something_else_stands_there},
            {"gone_or_closed", t_open_gone_or_closed},
            {"only_a_gap_is_marked", t_open_only_a_gap_is_marked},
            {"newest_has_microseconds", t_open_newest_has_microseconds})
