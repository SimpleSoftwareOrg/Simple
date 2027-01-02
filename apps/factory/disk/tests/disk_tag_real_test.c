#include <fcntl.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "apps/factory/disk/disk_walk.h"
#include "ctest/ctest.h"

enum {
    TAG_PATH_MAX = 512,
    TAG_NAME_MAX = 64,
    TAG_DATA_MAX = 4096,
    TAG_MANY_FILES = 499,
    TAG_SLOW_FILES = 200,
    TAG_LIMIT_MS = 500,
    TAG_SLOW_STEP_MS = 5,
    TAG_BLOCK_BYTES = 512,
    TAG_FD_SCAN_MAX = 1024,
    TAG_O_DIRECTORY = 00200000,
    TAG_O_CLOEXEC = 02000000
};

typedef struct tag_clock_t {
    uint64_t now_ms;
    uint64_t step_ms;
} tag_clock_t;

extern char *mkdtemp(char *template_name);
extern int openat(int dir_fd, const char *path, int flags, ...);
extern int unlinkat(int dir_fd, const char *path, int flags);
extern int lstat(const char *path, struct stat *buf);
extern int symlink(const char *target, const char *path);
extern int mkfifo(const char *path, mode_t mode);

static const char tag_valid_text[] = "Signature: 8a477f597d28d172789f06886806bc55\n";
static const char tag_other_text[] = "Not a cache directory signature at all here!!\n";
static const char tag_short_text[] = "Signature: 8a477f597d28d172789f06886806bc5";
static const char tag_space_text[] = " Signature: 8a477f597d28d172789f06886806bc55\n";

static disk_walk_room_t tag_room;
static char tag_root[TAG_PATH_MAX];
static char tag_other[TAG_PATH_MAX];
static char tag_path_a[TAG_PATH_MAX];
static char tag_path_b[TAG_PATH_MAX];
static char tag_path_c[TAG_PATH_MAX];
static char tag_path_d[TAG_PATH_MAX];
static char tag_path_e[TAG_PATH_MAX];
static char tag_name_buf[TAG_NAME_MAX];
static unsigned char tag_data[TAG_DATA_MAX];
static struct stat tag_stat_buf;

static uint64_t tag_clock_now(void *ctx) {
    tag_clock_t *clock = (tag_clock_t *)ctx;
    clock->now_ms += clock->step_ms;
    return clock->now_ms;
}

static void tag_clock_rest(void *ctx, uint64_t millis) {
    tag_clock_t *clock = (tag_clock_t *)ctx;
    clock->now_ms += millis;
}

static uint32_t tag_clock_pressure(void *ctx) {
    (void)ctx;
    return 0u;
}

static const disk_walk_sys_t tag_test_sys = {tag_clock_now, tag_clock_rest, tag_clock_pressure};

static bool tag_make_root(char *dest, size_t cap) {
    const char *base = getenv("TMPDIR");
    int wrote = snprintf(dest, cap, "%s/disk-tag-real-XXXXXX", base != NULL ? base : "/tmp");
    return wrote > 0 && (size_t)wrote < cap && mkdtemp(dest) != NULL;
}

static bool tag_join(char *dest, const char *base, const char *name) {
    int wrote = snprintf(dest, TAG_PATH_MAX, "%s/%s", base, name);
    return wrote > 0 && wrote < TAG_PATH_MAX;
}

static bool tag_make_dir(char *dest, const char *base, const char *name) {
    return tag_join(dest, base, name) && mkdir(dest, (mode_t)0700) == 0;
}

static bool tag_write_bytes(const char *path, const void *data, size_t len) {
    int file_fd = open(path, O_WRONLY | O_CREAT | O_TRUNC | TAG_O_CLOEXEC, (mode_t)0600);
    if (file_fd < 0) {
        return false;
    }
    ssize_t wrote = write(file_fd, data, len);
    return close(file_fd) == 0 && wrote == (ssize_t)len;
}

static bool tag_write_fill(const char *path, unsigned char byte) {
    memset(tag_data, byte, sizeof tag_data);
    return tag_write_bytes(path, tag_data, sizeof tag_data);
}

static bool tag_write_valid(const char *dir, char *out_path) {
    return tag_join(out_path, dir, "CACHEDIR.TAG") &&
           tag_write_bytes(out_path, tag_valid_text, sizeof tag_valid_text - 1u);
}

static bool tag_stat_bytes(const char *path, uint64_t *bytes) {
    if (lstat(path, &tag_stat_buf) != 0 || tag_stat_buf.st_blocks < 0) {
        return false;
    }
    *bytes = (uint64_t)tag_stat_buf.st_blocks * (uint64_t)TAG_BLOCK_BYTES;
    return true;
}

static bool tag_sum_list(const char *const *paths, uint32_t count, uint64_t *total) {
    uint64_t sum = 0u;
    for (uint32_t idx = 0u; idx < count; idx++) {
        uint64_t item = 0u;
        if (!tag_stat_bytes(paths[idx], &item)) {
            return false;
        }
        sum += item;
    }
    *total = sum;
    return true;
}

static uint64_t tag_open_fds(void) {
    uint64_t count = 0u;
    for (int descriptor = 0; descriptor < TAG_FD_SCAN_MAX; descriptor++) {
        if (fcntl(descriptor, F_GETFD) != -1) {
            count++;
        }
    }
    return count;
}

static void tag_run_walk(const char *dir, uint64_t limit_ms, tag_clock_t *clock, disk_result_t *res) {
    disk_walk_cfg_t cfg = {&tag_room, &tag_test_sys, clock, limit_ms};
    disk_walk_measure(&cfg, dir, res);
}

static bool tag_make_many_files(const char *dir, int32_t count) {
    int dir_fd = open(dir, O_RDONLY | TAG_O_DIRECTORY | TAG_O_CLOEXEC);
    if (dir_fd < 0) {
        return false;
    }
    bool good = true;
    for (int32_t idx = 0; idx < count && good; idx++) {
        int wrote = snprintf(tag_name_buf, sizeof tag_name_buf, "item_%04d", idx);
        int file_fd = wrote > 0 ? openat(dir_fd, tag_name_buf, O_WRONLY | O_CREAT | O_EXCL | TAG_O_CLOEXEC, (mode_t)0600) : -1;
        good = file_fd >= 0 && write(file_fd, "x", 1u) == 1 && close(file_fd) == 0;
    }
    return close(dir_fd) == 0 && good;
}

static void tag_remove_many_files(const char *dir, int32_t count) {
    int dir_fd = open(dir, O_RDONLY | TAG_O_DIRECTORY | TAG_O_CLOEXEC);
    if (dir_fd < 0) {
        return;
    }
    for (int32_t idx = 0; idx < count; idx++) {
        if (snprintf(tag_name_buf, sizeof tag_name_buf, "item_%04d", idx) > 0) {
            (void)unlinkat(dir_fd, tag_name_buf, 0);
        }
    }
    (void)unlinkat(dir_fd, "CACHEDIR.TAG", 0);
    (void)close(dir_fd);
    (void)rmdir(dir);
}

static bool tag_build_many_order(const char *dir, bool tag_first) {
    bool made_tag = false;
    if (tag_first) {
        made_tag = tag_write_valid(dir, tag_path_a);
    }
    bool made_files = tag_make_many_files(dir, TAG_MANY_FILES);
    if (!tag_first) {
        made_tag = tag_write_valid(dir, tag_path_a);
    }
    return made_tag && made_files;
}

static bool tag_check_single_bad_file(ctest_t *test, const char *name, const char *text, size_t len) {
    tag_clock_t clock = {0u, 0u};
    disk_result_t res;
    if (!tag_make_root(tag_root, sizeof tag_root) || !tag_join(tag_path_a, tag_root, name)) {
        return false;
    }
    bool good = tag_write_bytes(tag_path_a, text, len) && tag_join(tag_path_b, tag_root, "data") &&
                tag_write_fill(tag_path_b, 'd');
    if (good) {
        tag_run_walk(tag_root, 60000u, &clock, &res);
        CHECK_EQ_U64(test, (uint64_t)res.state, (uint64_t)DISK_WHOLE);
        CHECK_EQ_U64(test, res.entries, 3u);
        CHECK(test, res.bytes > 0u);
        CHECK_EQ_U64(test, res.rebuild, 0u);
    }
    (void)unlink(tag_path_a);
    (void)unlink(tag_path_b);
    (void)rmdir(tag_root);
    return good;
}

static bool tag_setup_link_or_mode(const char *kind) {
    if (strcmp(kind, "link") == 0) {
        return tag_make_root(tag_other, sizeof tag_other) && tag_write_valid(tag_other, tag_path_b) &&
               symlink(tag_path_b, tag_path_a) == 0;
    }
    return tag_write_valid(tag_root, tag_path_a) && chmod(tag_path_a, (mode_t)0000) == 0;
}

static void tag_setup_special(ctest_t *test, const char *kind) {
    if (strcmp(kind, "dir") == 0) {
        CHECK(test, mkdir(tag_path_a, (mode_t)0700) == 0);
        return;
    }
    if (strcmp(kind, "pipe") == 0) {
        CHECK(test, mkfifo(tag_path_a, (mode_t)0600) == 0);
        return;
    }
    CHECK(test, tag_setup_link_or_mode(kind));
}

static void tag_cleanup_special(const char *kind) {
    if (strcmp(kind, "mode0") == 0) {
        (void)chmod(tag_path_a, (mode_t)0600);
    }
    if (strcmp(kind, "dir") == 0) {
        (void)rmdir(tag_path_a);
    } else {
        (void)unlink(tag_path_a);
    }
    if (strcmp(kind, "link") == 0) {
        (void)unlink(tag_path_b);
        (void)rmdir(tag_other);
    }
    (void)rmdir(tag_root);
}

static void tag_check_special_entry(ctest_t *test, const char *kind) {
    tag_clock_t clock = {0u, 0u};
    disk_result_t res;
    CHECK(test, tag_make_root(tag_root, sizeof tag_root) && tag_join(tag_path_a, tag_root, "CACHEDIR.TAG"));
    tag_setup_special(test, kind);
    tag_run_walk(tag_root, 60000u, &clock, &res);
    CHECK_EQ_U64(test, (uint64_t)res.state, (uint64_t)DISK_WHOLE);
    CHECK_EQ_U64(test, res.entries, 2u);
    if (strcmp(kind, "mode0") != 0 || geteuid() != 0) {
        CHECK_EQ_U64(test, res.rebuild, 0u);
    }
    tag_cleanup_special(kind);
}

static bool tag_make_beside_tree(uint64_t *tagged_bytes) {
    const char *const tagged_list[3] = {tag_path_a, tag_path_c, tag_path_d};
    bool ok_dirs = tag_make_root(tag_root, sizeof tag_root) && tag_make_dir(tag_path_a, tag_root, "cache") &&
                   tag_make_dir(tag_path_b, tag_root, "keep");
    if (!ok_dirs) {
        return false;
    }
    bool ok_files = tag_write_valid(tag_path_a, tag_path_c) && tag_join(tag_path_d, tag_path_a, "out") &&
                    tag_write_fill(tag_path_d, 'o') && tag_join(tag_path_e, tag_path_b, "src") &&
                    tag_write_fill(tag_path_e, 's');
    return ok_files && tag_sum_list(tagged_list, 3u, tagged_bytes);
}

static void t_tagged_beside_untagged_and_root_tagged(ctest_t *test) {
    tag_clock_t clock = {0u, 0u};
    disk_result_t res;
    uint64_t tagged_bytes = 0u;
    CHECK(test, tag_make_beside_tree(&tagged_bytes));
    tag_run_walk(tag_root, 60000u, &clock, &res);
    CHECK_EQ_U64(test, (uint64_t)res.state, (uint64_t)DISK_WHOLE);
    CHECK_EQ_U64(test, res.rebuild, tagged_bytes);
    CHECK(test, res.rebuild > 0u && res.rebuild < res.bytes);
    tag_run_walk(tag_path_a, 60000u, &clock, &res);
    CHECK_EQ_U64(test, (uint64_t)res.state, (uint64_t)DISK_WHOLE);
    CHECK_EQ_U64(test, res.rebuild, res.bytes);
    CHECK_EQ_U64(test, res.rebuild, tagged_bytes);
    (void)unlink(tag_path_c);
    (void)unlink(tag_path_d);
    (void)unlink(tag_path_e);
    (void)rmdir(tag_path_a);
    (void)rmdir(tag_path_b);
    (void)rmdir(tag_root);
}

static void t_tag_first_and_last_of_500_entries(ctest_t *test) {
    tag_clock_t clock = {0u, 0u};
    const char *const root_list[1] = {tag_root};
    uint64_t first_own = 0u;
    uint64_t last_own = 0u;
    disk_result_t first_res;
    disk_result_t last_res;
    CHECK(test, tag_make_root(tag_root, sizeof tag_root) && tag_build_many_order(tag_root, true));
    tag_run_walk(tag_root, 60000u, &clock, &first_res);
    CHECK_EQ_U64(test, (uint64_t)first_res.state, (uint64_t)DISK_WHOLE);
    CHECK_EQ_U64(test, first_res.entries, (uint64_t)(TAG_MANY_FILES + 2));
    CHECK(test, first_res.rebuild > 0u);
    CHECK_EQ_U64(test, first_res.rebuild, first_res.bytes);
    CHECK(test, tag_sum_list(root_list, 1u, &first_own));
    tag_remove_many_files(tag_root, TAG_MANY_FILES);
    CHECK(test, tag_make_root(tag_root, sizeof tag_root) && tag_build_many_order(tag_root, false));
    tag_run_walk(tag_root, 60000u, &clock, &last_res);
    CHECK_EQ_U64(test, (uint64_t)last_res.state, (uint64_t)DISK_WHOLE);
    CHECK_EQ_U64(test, last_res.entries, (uint64_t)(TAG_MANY_FILES + 2));
    CHECK(test, last_res.rebuild > 0u);
    CHECK_EQ_U64(test, last_res.rebuild, last_res.bytes);
    CHECK(test, tag_sum_list(root_list, 1u, &last_own));
    CHECK_EQ_U64(test, first_res.rebuild - first_own, last_res.rebuild - last_own);
    tag_remove_many_files(tag_root, TAG_MANY_FILES);
}

static bool tag_make_nested_tree(uint64_t *root_only) {
    const char *const root_list[2] = {tag_root, tag_path_e};
    bool ok_root = tag_make_root(tag_root, sizeof tag_root) && tag_join(tag_path_e, tag_root, "keep") &&
                   tag_write_fill(tag_path_e, 'k');
    if (!ok_root) {
        return false;
    }
    bool ok_branch = tag_make_dir(tag_path_a, tag_root, "outer") && tag_make_dir(tag_path_b, tag_path_a, "mid") &&
                     tag_make_dir(tag_path_c, tag_path_b, "inner") && tag_write_valid(tag_path_a, tag_path_d) &&
                     tag_write_valid(tag_path_c, tag_other);
    return ok_branch && tag_sum_list(root_list, 2u, root_only);
}

static void t_tags_two_levels_apart_counted_once(ctest_t *test) {
    tag_clock_t clock = {0u, 0u};
    disk_result_t res;
    uint64_t root_only = 0u;
    CHECK(test, tag_make_nested_tree(&root_only));
    tag_run_walk(tag_root, 60000u, &clock, &res);
    CHECK_EQ_U64(test, (uint64_t)res.state, (uint64_t)DISK_WHOLE);
    CHECK(test, res.bytes > root_only);
    CHECK_EQ_U64(test, res.rebuild, res.bytes - root_only);
    (void)unlink(tag_other);
    (void)unlink(tag_path_d);
    (void)unlink(tag_path_e);
    (void)rmdir(tag_path_c);
    (void)rmdir(tag_path_b);
    (void)rmdir(tag_path_a);
    (void)rmdir(tag_root);
}

static bool tag_make_two_branches_tree(void) {
    bool ok_dirs = tag_make_root(tag_root, sizeof tag_root) && tag_make_dir(tag_path_a, tag_root, "alpha") &&
                   tag_make_dir(tag_path_b, tag_root, "beta") && tag_make_dir(tag_path_c, tag_root, "gamma");
    if (!ok_dirs) {
        return false;
    }
    return tag_write_valid(tag_path_a, tag_path_d) && tag_write_valid(tag_path_b, tag_path_e) &&
           tag_join(tag_other, tag_path_c, "raw") && tag_write_fill(tag_other, 'r');
}

static void t_two_tagged_branches_sum(ctest_t *test) {
    tag_clock_t clock = {0u, 0u};
    disk_result_t alpha_res;
    disk_result_t beta_res;
    disk_result_t whole_res;
    CHECK(test, tag_make_two_branches_tree());
    tag_run_walk(tag_path_a, 60000u, &clock, &alpha_res);
    tag_run_walk(tag_path_b, 60000u, &clock, &beta_res);
    tag_run_walk(tag_root, 60000u, &clock, &whole_res);
    CHECK_EQ_U64(test, (uint64_t)whole_res.state, (uint64_t)DISK_WHOLE);
    CHECK(test, alpha_res.bytes > 0u && beta_res.bytes > 0u);
    CHECK_EQ_U64(test, whole_res.rebuild, alpha_res.bytes + beta_res.bytes);
    CHECK(test, whole_res.rebuild < whole_res.bytes);
    (void)unlink(tag_other);
    (void)unlink(tag_path_d);
    (void)unlink(tag_path_e);
    (void)rmdir(tag_path_a);
    (void)rmdir(tag_path_b);
    (void)rmdir(tag_path_c);
    (void)rmdir(tag_root);
}

static void t_not_a_tag_bad_contents(ctest_t *test) {
    CHECK(test, tag_check_single_bad_file(test, "CACHEDIR.TAG", tag_other_text, sizeof tag_other_text - 1u));
    CHECK(test, tag_check_single_bad_file(test, "CACHEDIR.TAG", tag_short_text, sizeof tag_short_text - 1u));
    CHECK(test, tag_check_single_bad_file(test, "CACHEDIR.TAG", tag_space_text, sizeof tag_space_text - 1u));
}

static void t_not_a_tag_special_files_and_names(ctest_t *test) {
    tag_check_special_entry(test, "link");
    tag_check_special_entry(test, "dir");
    tag_check_special_entry(test, "pipe");
    tag_check_special_entry(test, "mode0");
    CHECK(test, tag_check_single_bad_file(test, "cachedir.tag", tag_valid_text, sizeof tag_valid_text - 1u));
    CHECK(test, tag_check_single_bad_file(test, "CACHEDIR.TAG2", tag_valid_text, sizeof tag_valid_text - 1u));
}

static bool tag_make_hardlink_tree(uint64_t *fixed_bytes, uint64_t *shared_bytes) {
    const char *const fixed_list[2] = {tag_path_a, tag_path_c};
    bool ok_dirs = tag_make_root(tag_root, sizeof tag_root) && tag_make_dir(tag_path_a, tag_root, "cache") &&
                   tag_make_dir(tag_path_b, tag_root, "keep");
    if (!ok_dirs) {
        return false;
    }
    bool ok_files = tag_write_valid(tag_path_a, tag_path_c) && tag_join(tag_path_d, tag_path_a, "shared") &&
                    tag_write_fill(tag_path_d, 'h') && tag_join(tag_path_e, tag_path_b, "shared") &&
                    link(tag_path_d, tag_path_e) == 0;
    return ok_files && tag_sum_list(fixed_list, 2u, fixed_bytes) && tag_stat_bytes(tag_path_d, shared_bytes);
}

static void t_hardlink_inside_and_outside_gets_half(ctest_t *test) {
    tag_clock_t clock = {0u, 0u};
    disk_result_t res;
    uint64_t fixed_bytes = 0u;
    uint64_t shared_bytes = 0u;
    CHECK(test, tag_make_hardlink_tree(&fixed_bytes, &shared_bytes));
    tag_run_walk(tag_root, 60000u, &clock, &res);
    CHECK_EQ_U64(test, (uint64_t)res.state, (uint64_t)DISK_WHOLE);
    CHECK(test, shared_bytes > 0u);
    CHECK_EQ_U64(test, res.rebuild, fixed_bytes + shared_bytes / 2u);
    (void)unlink(tag_path_e);
    (void)unlink(tag_path_d);
    (void)unlink(tag_path_c);
    (void)rmdir(tag_path_a);
    (void)rmdir(tag_path_b);
    (void)rmdir(tag_root);
}

static void t_closed_folder_below_a_tag_counts(ctest_t *test) {
    tag_clock_t clock = {0u, 0u};
    disk_result_t res;
    CHECK(test, tag_make_root(tag_root, sizeof tag_root) && tag_write_valid(tag_root, tag_path_a));
    CHECK(test, tag_make_dir(tag_path_b, tag_root, "closed"));
    CHECK(test, tag_make_many_files(tag_path_b, TAG_MANY_FILES) && chmod(tag_path_b, (mode_t)0000) == 0);
    tag_run_walk(tag_root, 60000u, &clock, &res);
    CHECK_EQ_U64(test, res.entries, 3u);
    CHECK(test, res.state == DISK_LEAST_UNREADABLE || geteuid() == 0);
    CHECK(test, res.bytes > 0u);
    CHECK_EQ_U64(test, res.rebuild, res.bytes);
    CHECK(test, chmod(tag_path_b, (mode_t)0700) == 0);
    tag_remove_many_files(tag_path_b, TAG_MANY_FILES);
    (void)rmdir(tag_path_b);
    (void)unlink(tag_path_a);
    (void)rmdir(tag_root);
}

static void t_time_limit_inside_tagged_folder(ctest_t *test) {
    tag_clock_t clock = {0u, TAG_SLOW_STEP_MS};
    disk_result_t res;
    bool made = tag_make_root(tag_root, sizeof tag_root) && tag_write_valid(tag_root, tag_path_a) &&
                tag_make_many_files(tag_root, TAG_SLOW_FILES);
    CHECK(test, made);
    tag_run_walk(tag_root, TAG_LIMIT_MS, &clock, &res);
    CHECK_EQ_U64(test, (uint64_t)res.state, (uint64_t)DISK_LEAST_TIME);
    CHECK_EQ_STR(test, disk_walk_state_name(res.state), "least:time");
    CHECK(test, res.rebuild <= res.bytes);
    tag_remove_many_files(tag_root, TAG_SLOW_FILES);
}

static void t_tag_walk_open_descriptors_unchanged(ctest_t *test) {
    tag_clock_t fast_clock = {0u, 0u};
    tag_clock_t slow_clock = {0u, TAG_SLOW_STEP_MS};
    disk_result_t res;
    uint64_t before = tag_open_fds();
    tag_run_walk("/tmp/disk-tag-real-does-not-exist", 1000u, &fast_clock, &res);
    CHECK_EQ_U64(test, res.rebuild, 0u);
    CHECK_EQ_U64(test, tag_open_fds(), before);
    CHECK(test, tag_make_root(tag_root, sizeof tag_root) && tag_write_valid(tag_root, tag_path_a) &&
                tag_make_many_files(tag_root, TAG_SLOW_FILES));
    tag_run_walk(tag_root, 60000u, &fast_clock, &res);
    CHECK_EQ_U64(test, (uint64_t)res.state, (uint64_t)DISK_WHOLE);
    CHECK_EQ_U64(test, tag_open_fds(), before);
    tag_run_walk(tag_root, TAG_LIMIT_MS, &slow_clock, &res);
    CHECK_EQ_U64(test, (uint64_t)res.state, (uint64_t)DISK_LEAST_TIME);
    CHECK_EQ_U64(test, tag_open_fds(), before);
    tag_remove_many_files(tag_root, TAG_SLOW_FILES);
    tag_check_special_entry(test, "pipe");
    tag_check_special_entry(test, "link");
    CHECK_EQ_U64(test, tag_open_fds(), before);
}

CTEST_SUITE("disk_tag_real",
            {"tagged_beside_untagged_and_root_tagged", t_tagged_beside_untagged_and_root_tagged},
            {"tag_first_and_last_of_500_entries", t_tag_first_and_last_of_500_entries},
            {"tags_two_levels_apart_counted_once", t_tags_two_levels_apart_counted_once},
            {"two_tagged_branches_sum", t_two_tagged_branches_sum},
            {"not_a_tag_bad_contents", t_not_a_tag_bad_contents},
            {"not_a_tag_special_files_and_names", t_not_a_tag_special_files_and_names},
            {"hardlink_inside_and_outside_gets_half", t_hardlink_inside_and_outside_gets_half},
            {"closed_folder_below_a_tag_counts", t_closed_folder_below_a_tag_counts},
            {"time_limit_inside_tagged_folder", t_time_limit_inside_tagged_folder},
            {"tag_walk_open_descriptors_unchanged", t_tag_walk_open_descriptors_unchanged})
