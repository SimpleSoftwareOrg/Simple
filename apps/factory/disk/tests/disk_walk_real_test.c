#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "apps/factory/disk/disk_walk.h"
#include "ctest/ctest.h"

enum { TEST_PATH_MAX = 512, TEST_NAME_MAX = 256, TEST_DATA_MAX = 4096, TEST_BIG_CHUNKS = 128, TEST_FD_SCAN_MAX = 1024 };
enum { TEST_MANY_FILES = 3000, TEST_SLOW_FILES = 200, TEST_LIMIT_MS = 1000, TEST_SLOW_STEP_MS = 5, TEST_DEPTH_OK = 63 };
enum { TEST_DEPTH_DEEP = 64, TEST_OLD_MTIME = 1700000100, TEST_NEW_MTIME = 1700005000, TEST_BLOCK_BYTES = 512 };
enum { TEST_HOLE_OFFSET = 1048576, TEST_O_DIRECTORY = 00200000, TEST_O_CLOEXEC = 02000000, TEST_AT_FDCWD = -100 };
enum { TEST_AT_SYMLINK_NOFOLLOW = 0x100, TEST_AT_REMOVEDIR = 0x200 };

typedef struct test_clock_t {
    uint64_t now_ms;
    uint64_t step_ms;
    uint32_t pressure;
    uint32_t clock_calls;
} test_clock_t;

extern char *mkdtemp(char *template_name);
extern int openat(int dir_fd, const char *path, int flags, ...);
extern int mkdirat(int dir_fd, const char *path, mode_t mode);
extern int unlinkat(int dir_fd, const char *path, int flags);
extern int lstat(const char *path, struct stat *buf);
extern int utimensat(int dir_fd, const char *path, const struct timespec times[2], int flags);
extern int symlink(const char *target, const char *path);

static disk_walk_room_t test_room;
static char test_root[TEST_PATH_MAX], test_other[TEST_PATH_MAX], test_long_name[TEST_NAME_MAX];
static char test_path_a[TEST_PATH_MAX], test_path_b[TEST_PATH_MAX];
static char test_path_c[TEST_PATH_MAX], test_path_d[TEST_PATH_MAX];
static unsigned char test_data[TEST_DATA_MAX];
static struct stat test_stat_buf;
static uint64_t test_sum_bytes, test_sum_entries, test_sum_newest;

static uint64_t disk_test_clock_now(void *ctx) {
    test_clock_t *clock = (test_clock_t *)ctx;
    clock->clock_calls++;
    clock->now_ms += clock->step_ms;
    return clock->now_ms;
}

static void disk_test_clock_rest(void *ctx, uint64_t millis) {
    test_clock_t *clock = (test_clock_t *)ctx;
    clock->now_ms += millis;
}

static uint32_t disk_test_clock_pressure(void *ctx) {
    test_clock_t *clock = (test_clock_t *)ctx;
    return clock->pressure;
}

static const disk_walk_sys_t disk_test_sys = {disk_test_clock_now, disk_test_clock_rest, disk_test_clock_pressure};

static bool disk_test_make_root(char *dest, size_t cap) {
    const char *base = getenv("TMPDIR");
    int wrote = snprintf(dest, cap, "%s/disk-walk-real-XXXXXX", base != NULL ? base : "/tmp");
    return wrote > 0 && (size_t)wrote < cap && mkdtemp(dest) != NULL;
}

static bool disk_test_write_sized(const char *path, size_t size, unsigned char fill) {
    int descriptor = open(path, O_WRONLY | O_CREAT | O_TRUNC | TEST_O_CLOEXEC, (mode_t)0600);
    if (descriptor < 0) {
        return false;
    }
    size_t done = 0u;
    memset(test_data, fill, sizeof test_data);
    while (done < size) {
        size_t chunk = size - done > sizeof test_data ? sizeof test_data : size - done;
        ssize_t wrote = write(descriptor, test_data, chunk);
        if (wrote <= 0) {
            (void)close(descriptor);
            return false;
        }
        done += (size_t)wrote;
    }
    return close(descriptor) == 0;
}

static bool disk_test_write_hole(const char *path) {
    int descriptor = open(path, O_WRONLY | O_CREAT | O_TRUNC | TEST_O_CLOEXEC, (mode_t)0600);
    unsigned char byte = 'z';
    if (descriptor < 0) {
        return false;
    }
    bool good = lseek(descriptor, (off_t)TEST_HOLE_OFFSET, SEEK_SET) == (off_t)TEST_HOLE_OFFSET &&
                write(descriptor, &byte, 1u) == 1;
    return close(descriptor) == 0 && good;
}

static bool disk_test_set_mtime(const char *path, time_t seconds) {
    struct timespec times[2] = {{seconds, 0}, {seconds, 0}};
    return utimensat(TEST_AT_FDCWD, path, times, TEST_AT_SYMLINK_NOFOLLOW) == 0;
}

static bool disk_test_lstat_add(const char *path) {
    if (lstat(path, &test_stat_buf) != 0) {
        return false;
    }
    if (test_stat_buf.st_blocks > 0) {
        test_sum_bytes += (uint64_t)test_stat_buf.st_blocks * (uint64_t)TEST_BLOCK_BYTES;
    }
    test_sum_entries++;
    if (test_stat_buf.st_mtime > 0 && (uint64_t)test_stat_buf.st_mtime > test_sum_newest) {
        test_sum_newest = (uint64_t)test_stat_buf.st_mtime;
    }
    return true;
}

static uint64_t disk_test_open_fds(void) {
    uint64_t count = 0u;
    for (int descriptor = 0; descriptor < TEST_FD_SCAN_MAX; descriptor++) {
        if (fcntl(descriptor, F_GETFD) != -1) {
            count++;
        }
    }
    return count;
}

static bool disk_test_join(char *dest, const char *base, const char *name) {
    int wrote = snprintf(dest, TEST_PATH_MAX, "%s/%s", base, name);
    return wrote > 0 && wrote < TEST_PATH_MAX;
}

static void disk_test_run_walk(const char *dir, uint64_t limit_ms, test_clock_t *clock, disk_result_t *res) {
    disk_walk_cfg_t cfg = {&test_room, &disk_test_sys, clock, limit_ms};
    disk_walk_measure(&cfg, dir, res);
}

static void disk_test_make_many(ctest_t *test, const char *dir, int32_t count) {
    int dir_fd = open(dir, O_RDONLY | TEST_O_DIRECTORY | TEST_O_CLOEXEC);
    CHECK(test, dir_fd >= 0);
    if (dir_fd < 0) {
        return;
    }
    for (int32_t idx = 0; idx < count; idx++) {
        int wrote = snprintf(test_long_name, sizeof test_long_name, "%0190d_%d", 0, idx);
        CHECK(test, wrote > 190 && (size_t)wrote < sizeof test_long_name);
        int file_fd = openat(dir_fd, test_long_name, O_WRONLY | O_CREAT | O_EXCL | TEST_O_CLOEXEC, (mode_t)0600);
        CHECK(test, file_fd >= 0 && close(file_fd) == 0);
    }
    CHECK(test, close(dir_fd) == 0);
}

static void disk_test_remove_many(const char *dir, int32_t count) {
    int dir_fd = open(dir, O_RDONLY | TEST_O_DIRECTORY | TEST_O_CLOEXEC);
    if (dir_fd < 0) {
        return;
    }
    for (int32_t idx = 0; idx < count; idx++) {
        if (snprintf(test_long_name, sizeof test_long_name, "%0190d_%d", 0, idx) > 0) {
            (void)unlinkat(dir_fd, test_long_name, 0);
        }
    }
    (void)close(dir_fd);
    (void)rmdir(dir);
}

static bool disk_test_make_chain(int32_t depth, bool with_deep_file) {
    int parent = open(test_root, O_RDONLY | TEST_O_DIRECTORY | TEST_O_CLOEXEC);
    if (parent < 0) {
        return false;
    }
    for (int32_t level = 0; level < depth; level++) {
        if (mkdirat(parent, "d", (mode_t)0700) != 0) {
            (void)close(parent);
            return false;
        }
        int next = openat(parent, "d", O_RDONLY | TEST_O_DIRECTORY | TEST_O_CLOEXEC);
        (void)close(parent);
        if (next < 0) {
            return false;
        }
        parent = next;
    }
    bool good = true;
    if (with_deep_file) {
        int file_fd = openat(parent, "deep", O_WRONLY | O_CREAT | O_EXCL | TEST_O_CLOEXEC, (mode_t)0600);
        good = file_fd >= 0 && write(file_fd, "data", 4u) == 4 && close(file_fd) == 0;
    }
    return close(parent) == 0 && good;
}

static void disk_test_remove_chain(int32_t depth, bool with_deep_file) {
    int chain_fds[TEST_DEPTH_DEEP + 1];
    chain_fds[0] = open(test_root, O_RDONLY | TEST_O_DIRECTORY | TEST_O_CLOEXEC);
    if (chain_fds[0] < 0) {
        return;
    }
    int32_t opened = 1;
    while (opened <= depth) {
        int next = openat(chain_fds[opened - 1], "d", O_RDONLY | TEST_O_DIRECTORY | TEST_O_CLOEXEC);
        if (next < 0) {
            break;
        }
        chain_fds[opened++] = next;
    }
    if (with_deep_file && opened == depth + 1) {
        (void)unlinkat(chain_fds[opened - 1], "deep", 0);
    }
    for (int32_t idx = opened - 1; idx > 0; idx--) {
        (void)close(chain_fds[idx]);
        (void)unlinkat(chain_fds[idx - 1], "d", TEST_AT_REMOVEDIR);
    }
    (void)close(chain_fds[0]);
}

static bool disk_test_set_basic_times(void) {
    if (!disk_test_set_mtime(test_path_a, TEST_OLD_MTIME) || !disk_test_set_mtime(test_path_b, TEST_NEW_MTIME)) {
        return false;
    }
    if (!disk_test_set_mtime(test_path_c, TEST_OLD_MTIME) || !disk_test_set_mtime(test_path_d, TEST_OLD_MTIME)) {
        return false;
    }
    return disk_test_set_mtime(test_root, TEST_OLD_MTIME);
}

static bool disk_test_make_dir_in(char *dest, const char *name) {
    return disk_test_join(dest, test_root, name) && mkdir(dest, (mode_t)0700) == 0;
}

static bool disk_test_build_basic_tree(void) {
    bool joined = disk_test_make_root(test_root, sizeof test_root) && disk_test_join(test_path_a, test_root, "small") &&
                  disk_test_join(test_path_b, test_root, "large") && disk_test_join(test_path_c, test_root, "hole") &&
                  disk_test_make_dir_in(test_path_d, "empty");
    if (!joined) {
        return false;
    }
    return disk_test_write_sized(test_path_a, 17u, 'a') && disk_test_write_sized(test_path_b, 5000u, 'b') &&
           disk_test_write_hole(test_path_c) && disk_test_set_basic_times();
}

static bool disk_test_sum_paths(const char *const *paths, uint32_t count) {
    test_sum_bytes = 0u;
    test_sum_entries = 0u;
    test_sum_newest = 0u;
    for (uint32_t idx = 0u; idx < count; idx++) {
        if (!disk_test_lstat_add(paths[idx])) {
            return false;
        }
    }
    return true;
}

static bool disk_test_setup_mode_zero(void) {
    bool ok_dirs = disk_test_make_root(test_root, sizeof test_root) &&
                   disk_test_join(test_path_a, test_root, "side") &&
                   disk_test_make_dir_in(test_path_b, "closed") &&
                   disk_test_join(test_path_c, test_path_b, "inside");
    if (!ok_dirs) {
        return false;
    }
    return disk_test_write_sized(test_path_a, TEST_DATA_MAX, 's') &&
           disk_test_write_sized(test_path_c, TEST_DATA_MAX, 'i');
}

static void t_disk_tree_sizes_hole_and_empty_folder(ctest_t *test) {
    test_clock_t clock = {0u, 0u, 0u, 0u};
    const char *const paths[5] = {test_root, test_path_a, test_path_b, test_path_c, test_path_d};
    disk_result_t res;
    CHECK(test, disk_test_build_basic_tree() && disk_test_sum_paths(paths, 5u));
    disk_test_run_walk(test_root, 60000u, &clock, &res);
    CHECK_EQ_U64(test, (uint64_t)res.state, (uint64_t)DISK_WHOLE);
    CHECK_EQ_STR(test, disk_walk_state_name(res.state), "whole");
    CHECK_EQ_U64(test, res.bytes, test_sum_bytes);
    CHECK_EQ_U64(test, res.entries, test_sum_entries);
    CHECK_EQ_I64(test, res.newest_us, (int64_t)TEST_NEW_MTIME * 1000000);
    (void)unlink(test_path_a);
    (void)unlink(test_path_b);
    (void)unlink(test_path_c);
    (void)rmdir(test_path_d);
    (void)rmdir(test_root);
}

static void t_disk_links_are_not_followed(ctest_t *test) {
    test_clock_t clock = {0u, 0u, 0u, 0u};
    disk_result_t tree_res;
    disk_result_t link_res;
    CHECK(test, disk_test_make_root(test_root, sizeof test_root));
    CHECK(test, disk_test_make_root(test_other, sizeof test_other));
    CHECK(test, disk_test_join(test_path_a, test_other, "big"));
    CHECK(test, disk_test_write_sized(test_path_a, TEST_DATA_MAX * TEST_BIG_CHUNKS, 'x'));
    CHECK(test, disk_test_join(test_path_b, test_root, "link"));
    CHECK(test, symlink(test_other, test_path_b) == 0);
    const char *const sum_list[2] = {test_root, test_path_b};
    CHECK(test, disk_test_sum_paths(sum_list, 2u));
    disk_test_run_walk(test_root, 60000u, &clock, &tree_res);
    CHECK_EQ_U64(test, (uint64_t)tree_res.state, (uint64_t)DISK_WHOLE);
    CHECK_EQ_U64(test, tree_res.entries, 2u);
    CHECK_EQ_U64(test, tree_res.bytes, test_sum_bytes);
    disk_test_run_walk(test_path_b, 60000u, &clock, &link_res);
    CHECK_EQ_U64(test, (uint64_t)link_res.state, (uint64_t)DISK_LEAST_UNREADABLE);
    CHECK_EQ_U64(test, link_res.bytes, 0u);
    CHECK_EQ_U64(test, link_res.entries, 0u);
    (void)unlink(test_path_b);
    (void)unlink(test_path_a);
    (void)rmdir(test_other);
    (void)rmdir(test_root);
}

static void disk_test_unlink_in(const char *dir, const char *name) {
    if (disk_test_join(test_other, dir, name)) {
        (void)unlink(test_other);
    }
}

static bool disk_test_link_three(uint64_t *file_bytes) {
    if (!disk_test_join(test_path_d, test_path_a, "shared") ||
        !disk_test_write_sized(test_path_d, TEST_DATA_MAX * 3u, 'h') || lstat(test_path_d, &test_stat_buf) != 0) {
        return false;
    }
    *file_bytes = (uint64_t)test_stat_buf.st_blocks * (uint64_t)TEST_BLOCK_BYTES;
    return disk_test_join(test_other, test_path_b, "shared") && link(test_path_d, test_other) == 0 &&
           disk_test_join(test_other, test_path_c, "shared") && link(test_path_d, test_other) == 0;
}

static bool disk_test_make_three_links(uint64_t *file_bytes, uint64_t *dirs_bytes) {
    const char *const dirs[4] = {test_root, test_path_a, test_path_b, test_path_c};
    bool made = disk_test_make_root(test_root, sizeof test_root) && disk_test_make_dir_in(test_path_a, "one") &&
                disk_test_make_dir_in(test_path_b, "two") && disk_test_make_dir_in(test_path_c, "three");
    if (!made || !disk_test_link_three(file_bytes) || !disk_test_sum_paths(dirs, 4u)) {
        return false;
    }
    *dirs_bytes = test_sum_bytes;
    return true;
}

static void t_disk_three_names_counted_once(ctest_t *test) {
    test_clock_t clock = {0u, 0u, 0u, 0u};
    uint64_t file_bytes = 0u;
    uint64_t dirs_bytes = 0u;
    disk_result_t whole_res;
    disk_result_t one_res;
    CHECK(test, disk_test_make_three_links(&file_bytes, &dirs_bytes));
    disk_test_run_walk(test_root, 60000u, &clock, &whole_res);
    CHECK_EQ_U64(test, (uint64_t)whole_res.state, (uint64_t)DISK_WHOLE);
    CHECK_EQ_U64(test, whole_res.entries, 7u);
    CHECK(test, whole_res.bytes >= dirs_bytes + file_bytes - 2u && whole_res.bytes <= dirs_bytes + file_bytes);
    disk_test_run_walk(test_path_a, 60000u, &clock, &one_res);
    CHECK_EQ_U64(test, (uint64_t)one_res.state, (uint64_t)DISK_WHOLE);
    CHECK(test, lstat(test_path_a, &test_stat_buf) == 0);
    CHECK_EQ_U64(test, one_res.bytes, (uint64_t)test_stat_buf.st_blocks * TEST_BLOCK_BYTES + file_bytes / 3u);
    (void)unlink(test_path_d);
    disk_test_unlink_in(test_path_b, "shared");
    disk_test_unlink_in(test_path_c, "shared");
    (void)rmdir(test_path_a);
    (void)rmdir(test_path_b);
    (void)rmdir(test_path_c);
    (void)rmdir(test_root);
}

static void t_disk_mode_zero_folder(ctest_t *test) {
    test_clock_t clock = {0u, 0u, 0u, 0u};
    const char *const sum_list[3] = {test_root, test_path_a, test_path_b};
    disk_result_t res;
    CHECK(test, disk_test_setup_mode_zero() && disk_test_sum_paths(sum_list, 3u));
    CHECK(test, chmod(test_path_b, (mode_t)0000) == 0);
    disk_test_run_walk(test_root, 60000u, &clock, &res);
    if (geteuid() == 0) {
        CHECK_EQ_U64(test, (uint64_t)res.state, (uint64_t)DISK_WHOLE);
        CHECK_EQ_U64(test, res.entries, 4u);
    } else {
        CHECK_EQ_U64(test, (uint64_t)res.state, (uint64_t)DISK_LEAST_UNREADABLE);
        CHECK_EQ_STR(test, disk_walk_state_name(res.state), "least:unreadable");
        CHECK_EQ_U64(test, res.entries, 3u);
        CHECK_EQ_U64(test, res.bytes, test_sum_bytes);
    }
    (void)chmod(test_path_b, (mode_t)0700);
    (void)unlink(test_path_c);
    (void)rmdir(test_path_b);
    (void)unlink(test_path_a);
    (void)rmdir(test_root);
}

static void t_disk_depth_limit_63_and_64(ctest_t *test) {
    test_clock_t clock = {0u, 0u, 0u, 0u};
    disk_result_t ok_res;
    disk_result_t deep_res;
    CHECK(test, disk_test_make_root(test_root, sizeof test_root));
    CHECK(test, disk_test_join(test_path_a, test_root, "side"));
    CHECK(test, disk_test_write_sized(test_path_a, TEST_DATA_MAX, 'k'));
    CHECK(test, lstat(test_path_a, &test_stat_buf) == 0);
    uint64_t side_bytes = (uint64_t)test_stat_buf.st_blocks * (uint64_t)TEST_BLOCK_BYTES;
    CHECK(test, disk_test_make_chain(TEST_DEPTH_OK, false));
    disk_test_run_walk(test_root, 60000u, &clock, &ok_res);
    CHECK_EQ_U64(test, (uint64_t)ok_res.state, (uint64_t)DISK_WHOLE);
    CHECK_EQ_U64(test, ok_res.entries, (uint64_t)(TEST_DEPTH_OK + 2));
    CHECK(test, ok_res.bytes >= side_bytes);
    disk_test_remove_chain(TEST_DEPTH_OK, false);
    CHECK(test, disk_test_make_chain(TEST_DEPTH_DEEP, true));
    disk_test_run_walk(test_root, 60000u, &clock, &deep_res);
    CHECK_EQ_U64(test, (uint64_t)deep_res.state, (uint64_t)DISK_LEAST_DEPTH);
    CHECK_EQ_STR(test, disk_walk_state_name(deep_res.state), "least:depth");
    CHECK_EQ_U64(test, deep_res.entries, (uint64_t)(TEST_DEPTH_DEEP + 2));
    CHECK(test, deep_res.bytes >= ok_res.bytes && deep_res.bytes >= side_bytes);
    disk_test_remove_chain(TEST_DEPTH_DEEP, true);
    (void)unlink(test_path_a);
    (void)rmdir(test_root);
}

static void t_disk_three_thousand_long_names(ctest_t *test) {
    test_clock_t clock = {0u, 0u, 0u, 0u};
    disk_result_t res;
    if (disk_test_make_root(test_root, sizeof test_root)) {
        disk_test_make_many(test, test_root, TEST_MANY_FILES);
    } else {
        CHECK(test, false);
        return;
    }
    CHECK(test, lstat(test_root, &test_stat_buf) == 0);
    uint64_t dir_bytes = (uint64_t)test_stat_buf.st_blocks * (uint64_t)TEST_BLOCK_BYTES;
    disk_test_run_walk(test_root, 60000u, &clock, &res);
    CHECK_EQ_U64(test, (uint64_t)res.state, (uint64_t)DISK_WHOLE);
    CHECK_EQ_U64(test, res.entries, (uint64_t)(TEST_MANY_FILES + 1));
    CHECK_EQ_U64(test, res.bytes, dir_bytes);
    disk_test_remove_many(test_root, TEST_MANY_FILES);
}

static void t_disk_slow_clock_ends_with_least_time(ctest_t *test) {
    test_clock_t clock = {0u, TEST_SLOW_STEP_MS, 0u, 0u};
    disk_result_t res;
    CHECK(test, disk_test_make_root(test_root, sizeof test_root));
    disk_test_make_many(test, test_root, TEST_SLOW_FILES);
    disk_test_run_walk(test_root, TEST_LIMIT_MS, &clock, &res);
    CHECK_EQ_U64(test, (uint64_t)res.state, (uint64_t)DISK_LEAST_TIME);
    CHECK_EQ_STR(test, disk_walk_state_name(res.state), "least:time");
    CHECK(test, res.entries > 1u);
    CHECK(test, res.entries < (uint64_t)(TEST_SLOW_FILES + 1));
    CHECK(test, clock.now_ms <= TEST_LIMIT_MS + 2000u);
    disk_test_remove_many(test_root, TEST_SLOW_FILES);
}

static void t_disk_second_dir_after_time_limit(ctest_t *test) {
    test_clock_t slow_clock = {0u, TEST_SLOW_STEP_MS, 0u, 0u};
    test_clock_t fast_clock = {0u, 0u, 0u, 0u};
    disk_result_t first_res;
    disk_result_t second_res;
    CHECK(test, disk_test_make_root(test_root, sizeof test_root));
    CHECK(test, disk_test_make_root(test_other, sizeof test_other));
    disk_test_make_many(test, test_root, TEST_SLOW_FILES);
    CHECK(test, disk_test_join(test_path_a, test_other, "kept"));
    CHECK(test, disk_test_write_sized(test_path_a, TEST_DATA_MAX, 'q'));
    CHECK(test, disk_test_set_mtime(test_path_a, TEST_NEW_MTIME));
    CHECK(test, disk_test_set_mtime(test_other, TEST_OLD_MTIME));
    const char *const sum_list[2] = {test_other, test_path_a};
    CHECK(test, disk_test_sum_paths(sum_list, 2u));
    disk_test_run_walk(test_root, TEST_LIMIT_MS, &slow_clock, &first_res);
    CHECK_EQ_U64(test, (uint64_t)first_res.state, (uint64_t)DISK_LEAST_TIME);
    disk_test_run_walk(test_other, TEST_LIMIT_MS, &fast_clock, &second_res);
    CHECK_EQ_U64(test, (uint64_t)second_res.state, (uint64_t)DISK_WHOLE);
    CHECK_EQ_U64(test, second_res.bytes, test_sum_bytes);
    CHECK_EQ_U64(test, second_res.entries, test_sum_entries);
    CHECK_EQ_I64(test, second_res.newest_us, (int64_t)TEST_NEW_MTIME * 1000000);
    disk_test_remove_many(test_root, TEST_SLOW_FILES);
    (void)unlink(test_path_a);
    (void)rmdir(test_other);
}

static void t_disk_open_descriptors_unchanged(ctest_t *test) {
    test_clock_t slow_clock = {0u, TEST_SLOW_STEP_MS, 0u, 0u};
    test_clock_t fast_clock = {0u, 0u, 0u, 0u};
    disk_result_t res;
    uint64_t before = disk_test_open_fds();
    disk_test_run_walk("/tmp/disk-walk-real-does-not-exist", 1000u, &fast_clock, &res);
    CHECK_EQ_U64(test, (uint64_t)res.state, (uint64_t)DISK_LEAST_UNREADABLE);
    CHECK_EQ_U64(test, disk_test_open_fds(), before);
    CHECK(test, disk_test_make_root(test_root, sizeof test_root));
    CHECK(test, disk_test_make_chain(TEST_DEPTH_DEEP, true));
    disk_test_run_walk(test_root, 60000u, &fast_clock, &res);
    CHECK_EQ_U64(test, (uint64_t)res.state, (uint64_t)DISK_LEAST_DEPTH);
    CHECK_EQ_U64(test, disk_test_open_fds(), before);
    disk_test_remove_chain(TEST_DEPTH_DEEP, true);
    disk_test_make_many(test, test_root, TEST_SLOW_FILES);
    disk_test_run_walk(test_root, TEST_LIMIT_MS, &slow_clock, &res);
    CHECK_EQ_U64(test, (uint64_t)res.state, (uint64_t)DISK_LEAST_TIME);
    CHECK_EQ_U64(test, disk_test_open_fds(), before);
    disk_test_remove_many(test_root, TEST_SLOW_FILES);
}

CTEST_SUITE("disk_walk_real", {"tree_sizes_hole_and_empty_folder", t_disk_tree_sizes_hole_and_empty_folder},
            {"links_are_not_followed", t_disk_links_are_not_followed},
            {"three_names_counted_once", t_disk_three_names_counted_once},
            {"mode_zero_folder", t_disk_mode_zero_folder},
            {"depth_limit_63_and_64", t_disk_depth_limit_63_and_64},
            {"three_thousand_long_names", t_disk_three_thousand_long_names},
            {"slow_clock_ends_with_least_time", t_disk_slow_clock_ends_with_least_time},
            {"second_dir_after_time_limit", t_disk_second_dir_after_time_limit},
            {"open_descriptors_unchanged", t_disk_open_descriptors_unchanged})
