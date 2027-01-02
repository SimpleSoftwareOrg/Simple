#include <fcntl.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "apps/factory/disk_watch/disk_watch_sys.h"
#include "ctest/ctest.h"
#include "lib/fmt/diskline/diskline.h"

extern char *mkdtemp(char *template_name);
extern int symlink(const char *target, const char *path);

enum {
    REAL_PATH_MAX = 256,
    REAL_OUT_CAP = 65536
};

typedef struct real_cap_ctx_t {
    disk_watch_sys_ctx_t sys;
    uint32_t out_len;
    char out_buf[REAL_OUT_CAP];
} real_cap_ctx_t;

static disk_walk_room_t real_room;
static disk_watch_args_t real_args;
static disk_watch_state_t real_state;
static real_cap_ctx_t real_cap;
static diskline real_line;
static char real_root_a[64];
static char real_root_b[64];
static char real_ext[64];
static char real_single[64];
static const char real_tag[] = "Signature: 8a477f597d28d172789f06886806bc55";
static uint32_t real_ticks;
static uint32_t real_tick_stop;
static char real_tmp[REAL_PATH_MAX];
static char real_arg_a[128];
static char real_arg_b[128];
static char real_list[128];
static char real_prog[] = "factory-disk";
static char real_cmd[] = "watch";
static char real_sec[] = "0";

static bool real_cap_write(void *ctx, const char *data, size_t len) {
    real_cap_ctx_t *cap = (real_cap_ctx_t *)ctx;
    if (cap->out_len + len > REAL_OUT_CAP) {
        return false;
    }
    memcpy(cap->out_buf + cap->out_len, data, len);
    cap->out_len += (uint32_t)len;
    return true;
}

static uint64_t real_wrap_now(void *ctx) {
    real_cap_ctx_t *cap = (real_cap_ctx_t *)ctx;
    return disk_watch_ops_real.now_ms(&cap->sys);
}

static void real_wrap_rest(void *ctx, uint64_t millis) {
    real_cap_ctx_t *cap = (real_cap_ctx_t *)ctx;
    disk_watch_ops_real.rest_ms(&cap->sys, millis);
}

static bool real_wrap_check(void *ctx) {
    real_cap_ctx_t *cap = (real_cap_ctx_t *)ctx;
    return disk_watch_ops_real.check_out(&cap->sys);
}

static bool real_wrap_stat(void *ctx, const disk_watch_root_t *root, disk_watch_root_info_t *info) {
    real_cap_ctx_t *cap = (real_cap_ctx_t *)ctx;
    return disk_watch_ops_real.root_stat(&cap->sys, root, info);
}

static bool real_wrap_list(void *ctx, const disk_watch_list_req_t *req) {
    real_cap_ctx_t *cap = (real_cap_ctx_t *)ctx;
    return disk_watch_ops_real.list_folders(&cap->sys, req);
}

static bool real_wrap_measure(void *ctx, const disk_watch_measure_req_t *req, disk_result_t *result) {
    real_cap_ctx_t *cap = (real_cap_ctx_t *)ctx;
    return disk_watch_ops_real.measure_folder(&cap->sys, req, result);
}

static const disk_watch_ops_t real_cap_ops = {
    real_wrap_now,
    real_wrap_rest,
    real_wrap_check,
    real_cap_write,
    real_wrap_stat,
    real_wrap_list,
    real_wrap_measure,
};

static bool real_make_dir(const char *base, const char *name, mode_t mode) {
    int wrote = snprintf(real_tmp, sizeof real_tmp, "%s/%s", base, name);
    return wrote > 0 && (size_t)wrote < sizeof real_tmp && mkdir(real_tmp, mode) == 0;
}

static bool real_make_file(const char *base, const char *name, const char *text) {
    int wrote = snprintf(real_tmp, sizeof real_tmp, "%s/%s", base, name);
    if (wrote <= 0 || (size_t)wrote >= sizeof real_tmp) {
        return false;
    }
    int desc = open(real_tmp, O_WRONLY | O_CREAT | O_EXCL, (mode_t)0600);
    size_t len = strlen(text);
    return desc >= 0 && write(desc, text, len) == (ssize_t)len && close(desc) == 0;
}

static bool real_setup_subdirs(void) {
    static const char *const names[7] = {
        "alpha", "beta", "hide_me_secret", "alpha/deep_secret_xyz",
        "alpha/locked_dir", "alpha/locked_dir/inner_secret_qrs", NULL,
    };
    for (uint32_t idx = 0u; names[idx] != NULL; idx++) {
        if (!real_make_dir(real_root_a, names[idx], (mode_t)0700)) {
            return false;
        }
    }
    return real_make_dir(real_root_b, "nested_child", (mode_t)0700) && real_make_file(real_root_a, "plain_file", "abc") &&
           real_make_file(real_root_a, "alpha/CACHEDIR.TAG", real_tag);
}

static const char *real_base(void) {
    const char *base = getenv("TMPDIR");
    return base != NULL && chdir(base) == 0 ? "/proc/self/cwd" : "/tmp";
}

static bool real_make_roots(void) {
    if (snprintf(real_root_a, sizeof real_root_a, "%s/dw-a-XXXXXX", real_base()) <= 0 || mkdtemp(real_root_a) == NULL) {
        return false;
    }
    if (snprintf(real_ext, sizeof real_ext, "%s/dw-e-XXXXXX", real_base()) <= 0 || mkdtemp(real_ext) == NULL) {
        return false;
    }
    return snprintf(real_root_b, sizeof real_root_b, "%s/nested_root", real_root_a) > 0 && mkdir(real_root_b, (mode_t)0700) == 0;
}

static bool real_setup_tree(void) {
    if (!real_make_roots() || !real_setup_subdirs()) {
        return false;
    }
    if (snprintf(real_tmp, sizeof real_tmp, "%s/alpha/locked_dir", real_root_a) <= 0 || chmod(real_tmp, (mode_t)0000) != 0) {
        return false;
    }
    return snprintf(real_tmp, sizeof real_tmp, "%s/ln_dir", real_root_a) > 0 && symlink(real_ext, real_tmp) == 0;
}

static void real_cleanup_tree(void) {
    (void)snprintf(real_tmp, sizeof real_tmp, "%s/alpha/locked_dir", real_root_a);
    (void)chmod(real_tmp, (mode_t)0700);
    (void)snprintf(real_tmp, sizeof real_tmp, "%s/alpha/locked_dir/inner_secret_qrs", real_root_a);
    (void)rmdir(real_tmp);
    (void)snprintf(real_tmp, sizeof real_tmp, "%s/alpha/locked_dir", real_root_a);
    (void)rmdir(real_tmp);
    (void)snprintf(real_tmp, sizeof real_tmp, "%s/alpha/deep_secret_xyz", real_root_a);
    (void)rmdir(real_tmp);
    (void)snprintf(real_tmp, sizeof real_tmp, "%s/alpha/CACHEDIR.TAG", real_root_a);
    (void)unlink(real_tmp);
    (void)snprintf(real_tmp, sizeof real_tmp, "%s/alpha", real_root_a);
    (void)rmdir(real_tmp);
    (void)snprintf(real_tmp, sizeof real_tmp, "%s/beta", real_root_a);
    (void)rmdir(real_tmp);
    (void)snprintf(real_tmp, sizeof real_tmp, "%s/hide_me_secret", real_root_a);
    (void)rmdir(real_tmp);
    (void)snprintf(real_tmp, sizeof real_tmp, "%s/ln_dir", real_root_a);
    (void)unlink(real_tmp);
    (void)snprintf(real_tmp, sizeof real_tmp, "%s/plain_file", real_root_a);
    (void)unlink(real_tmp);
    (void)snprintf(real_tmp, sizeof real_tmp, "%s/nested_child", real_root_b);
    (void)rmdir(real_tmp);
    (void)rmdir(real_root_b);
    (void)rmdir(real_root_a);
    (void)rmdir(real_ext);
}

static bool real_buf_contains(const char *hay, uint32_t hay_len, const char *needle) {
    size_t nlen = strlen(needle);
    if (nlen == 0u || nlen > hay_len) {
        return false;
    }
    for (uint32_t idx = 0u; idx <= hay_len - (uint32_t)nlen; idx++) {
        if (memcmp(hay + idx, needle, nlen) == 0) {
            return true;
        }
    }
    return false;
}

static bool real_find_kind(diskline_kind kind, uint8_t root, uint64_t number, diskline *out) {
    core_str_t rest = {real_cap.out_buf, real_cap.out_len};
    core_str_t part;
    while (rest.len > 0u && diskline_next(&rest, &part)) {
        if (!diskline_read(part, out)) {
            return false;
        }
        if (out->kind == kind && out->root == root && out->number == number) {
            return true;
        }
    }
    return false;
}

static void real_check_gone(ctest_t *test, uint64_t beta_num) {
    char *words_two[] = {real_prog, real_cmd, real_sec, real_list, real_arg_a, real_arg_b};
    CHECK(test, snprintf(real_tmp, sizeof real_tmp, "%s/beta", real_root_a) > 0 && rmdir(real_tmp) == 0);
    CHECK(test, snprintf(real_list, sizeof real_list, "0-%016llx-30", (unsigned long long)beta_num) > 0);
    CHECK(test, disk_watch_cli_parse(6, words_two, &real_args));
    real_cap.out_len = 0u;
    CHECK_EQ_I64(test, disk_watch_run(&real_args, &real_cap_ops, &real_cap, &real_state), 0);
    CHECK(test, real_find_kind(DISKLINE_GONE, 0u, beta_num, &real_line));
}

static void real_check_absent(ctest_t *test) {
    static const char *const absent[7] = {
        "deep_secret_xyz", "inner_secret_qrs", "hide_me_secret",
        "nested_root", "ln_dir", "plain_file", NULL,
    };
    core_str_t rest = {real_cap.out_buf, real_cap.out_len};
    core_str_t part;
    while (rest.len > 0u && diskline_next(&rest, &part)) {
        CHECK(test, diskline_read(part, &real_line));
        bool is_root_b_free = real_line.kind == DISKLINE_FREE && real_line.root == 1u;
        for (uint32_t idx = 0u; absent[idx] != NULL; idx++) {
            if (is_root_b_free && strcmp(absent[idx], "nested_root") == 0) {
                continue;
            }
            CHECK(test, !real_buf_contains(part.ptr, part.len & UINT32_MAX, absent[idx]));
        }
    }
}

static void real_check_found_and_size(ctest_t *test, uint64_t alpha_num, uint64_t beta_num, uint64_t hide_num) {
    uint64_t nested_num = disk_watch_fnv1a(real_root_b, strlen(real_root_b), "nested_child", 12u);
    CHECK(test, real_find_kind(DISKLINE_FOUND, 0u, beta_num, &real_line));
    CHECK(test, real_find_kind(DISKLINE_FOUND, 0u, hide_num, &real_line) && real_line.hidden == 1u);
    CHECK(test, real_find_kind(DISKLINE_FOUND, 1u, nested_num, &real_line));
    CHECK(test, real_find_kind(DISKLINE_SIZE, 0u, alpha_num, &real_line));
    CHECK(test, real_line.newest_us > 1000000000000000);
    CHECK(test, real_line.bytes > 0u);
    CHECK_EQ_U64(test, real_line.rebuild, real_line.bytes);
}

static void t_real_privacy_and_gone(ctest_t *test) {
    char *words_one[] = {real_prog, real_cmd, real_sec, real_list, real_arg_a, real_arg_b};
    CHECK(test, real_setup_tree());
    uint64_t alpha_num = disk_watch_fnv1a(real_root_a, strlen(real_root_a), "alpha", 5u);
    uint64_t beta_num = disk_watch_fnv1a(real_root_a, strlen(real_root_a), "beta", 4u);
    uint64_t hide_num = disk_watch_fnv1a(real_root_a, strlen(real_root_a), "hide_me_secret", 14u);
    CHECK(test, snprintf(real_arg_a, sizeof real_arg_a, "%s:0:1:-hide_me_secret", real_root_a) > 0);
    CHECK(test, snprintf(real_arg_b, sizeof real_arg_b, "%s:0:1", real_root_b) > 0);
    CHECK(test, snprintf(real_list, sizeof real_list, "0-%016llx-30", (unsigned long long)alpha_num) > 0);
    CHECK(test, disk_watch_cli_parse(6, words_one, &real_args));
    memset(&real_cap, 0, sizeof real_cap);
    real_cap.sys.room = &real_room;
    CHECK_EQ_I64(test, disk_watch_run(&real_args, &real_cap_ops, &real_cap, &real_state), 0);
    real_check_absent(test);
    real_check_found_and_size(test, alpha_num, beta_num, hide_num);
    real_check_gone(test, beta_num);
    real_cleanup_tree();
}

static bool real_single_start(void) {
    if (snprintf(real_single, sizeof real_single, "%s/dw-s-XXXXXX", real_base()) <= 0 || mkdtemp(real_single) == NULL) {
        return false;
    }
    return real_make_dir(real_single, "child", (mode_t)0700) && real_make_file(real_single, "child/one", "1") &&
           real_make_file(real_single, "child/two", "2") && real_make_file(real_single, "child/three", "3");
}

static void real_single_finish(void) {
    static const char *const names[] = {"child/one", "child/two", "child/three"};
    for (uint32_t idx = 0u; idx < sizeof names / sizeof names[0]; idx++) {
        (void)snprintf(real_tmp, sizeof real_tmp, "%s/%s", real_single, names[idx]);
        (void)unlink(real_tmp);
    }
    (void)snprintf(real_tmp, sizeof real_tmp, "%s/child", real_single);
    (void)rmdir(real_tmp);
    (void)rmdir(real_single);
}

static bool real_single_parse(uint64_t child_num) {
    char *words[] = {real_prog, real_cmd, real_sec, real_list, real_arg_a};
    return snprintf(real_arg_a, sizeof real_arg_a, "%s:0:1", real_single) > 0 &&
           snprintf(real_list, sizeof real_list, "0-%016llx-30", (unsigned long long)child_num) > 0 &&
           disk_watch_cli_parse(5, words, &real_args);
}

static void t_real_root_that_cannot_be_searched(ctest_t *test) {
    CHECK(test, real_single_start());
    uint64_t child_num = disk_watch_fnv1a(real_single, strlen(real_single), "child", 5u);
    CHECK(test, real_single_parse(child_num));
    memset(&real_cap, 0, sizeof real_cap);
    real_cap.sys.room = &real_room;
    CHECK(test, chmod(real_single, (mode_t)0600) == 0);
    CHECK_EQ_I64(test, disk_watch_run(&real_args, &real_cap_ops, &real_cap, &real_state), 0);
    CHECK(test, chmod(real_single, (mode_t)0700) == 0);
    CHECK(test, !real_find_kind(DISKLINE_GONE, 0u, child_num, &real_line));
    CHECK(test, real_find_kind(DISKLINE_END, 0u, 0u, &real_line));
    CHECK(test, real_line.done == 0u || geteuid() == 0);
    real_single_finish();
}

static bool real_count_tick(disk_watch_state_t *state) {
    (void)state;
    real_ticks++;
    return real_ticks != real_tick_stop;
}

static const disk_watch_tick_ops_t real_count_tick_ops = {.on_tick = real_count_tick};

static bool real_measure_child(uint32_t stop, disk_result_t *result) {
    static disk_watch_root_t root;
    static disk_watch_root_info_t info;
    size_t len = strlen(real_single);
    memset(&root, 0, sizeof root);
    memcpy(root.path, real_single, len);
    root.path_len = (uint8_t)(len & UINT8_MAX);
    real_cap.sys.room = &real_room;
    if (!disk_watch_ops_real.root_stat(&real_cap.sys, &root, &info)) {
        return false;
    }
    real_ticks = 0u;
    real_tick_stop = stop;
    disk_watch_measure_req_t req = {&root, info.dev, "child", 5u, 60000u, &real_count_tick_ops, &real_state};
    return disk_watch_ops_real.measure_folder(&real_cap.sys, &req, result);
}

static void t_real_walk_asks_after_every_entry(ctest_t *test) {
    static disk_result_t result;
    CHECK(test, real_single_start());
    CHECK(test, real_measure_child(UINT32_MAX, &result));
    CHECK_EQ_U64(test, result.state, DISK_WHOLE);
    CHECK_EQ_U64(test, result.entries, 4u);
    CHECK(test, real_ticks >= 3u);
    CHECK(test, !real_measure_child(2u, &result));
    CHECK_EQ_U64(test, real_ticks, 2u);
    real_single_finish();
}

static void t_real_only_urgent_brakes_by_the_minute(ctest_t *test) {
    CHECK(test, disk_watch_sys_brake(0u) == disk_walk_sys_real.pressure);
    CHECK(test, disk_watch_sys_brake(0u) != disk_watch_sys_pressure);
    CHECK(test, disk_watch_sys_brake(DISK_WATCH_PRESSURE_HIGH) == disk_watch_sys_pressure);
}

CTEST_SUITE("disk_watch_real",
            {"privacy_and_gone", t_real_privacy_and_gone},
            {"root_that_cannot_be_searched", t_real_root_that_cannot_be_searched},
            {"walk_asks_after_every_entry", t_real_walk_asks_after_every_entry},
            {"only_urgent_brakes_by_the_minute", t_real_only_urgent_brakes_by_the_minute})
