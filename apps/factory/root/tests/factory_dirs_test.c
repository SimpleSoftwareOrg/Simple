#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/root/factory_dirs.h"
#include "ctest/ctest.h"

enum { MADE_MAX = 8, PATH_ROOM = 64, OPENED_FD = 7, KEY_FD = 9 };

static char made[MADE_MAX][PATH_ROOM];
static uint32_t made_count;
static char opened[PATH_ROOM];
static uint32_t opened_count;
static uint32_t closed_count;
static bool toolchains_there;
static const char *key_text;
static size_t key_at;

static void keep_path(char *into, const char *path) {
    size_t len = strlen(path);
    if (len >= PATH_ROOM) len = PATH_ROOM - 1u;
    memcpy(into, path, len);
    into[len] = 0;
}

static int64_t fake_mkdir(void *ctx, const char *path, unsigned mode) {
    (void)ctx;
    (void)mode;
    if (made_count < MADE_MAX) keep_path(made[made_count], path);
    made_count++;
    return 0;
}

static int64_t fake_open_dir(void *ctx, const char *path) {
    (void)ctx;
    if (strcmp(path, "/t/tree") == 0 && !toolchains_there) return -1;
    keep_path(opened, path);
    opened_count++;
    return OPENED_FD;
}

static int64_t fake_close(void *ctx, int descriptor) {
    (void)ctx;
    (void)descriptor;
    closed_count++;
    return 0;
}

static int64_t key_open(void *ctx, const char *path) {
    (void)ctx;
    key_at = 0;
    return key_text != NULL && strcmp(path, "/k/model.key") == 0 ? KEY_FD : -1;
}

static int64_t key_mode(void *ctx, int64_t descriptor) {
    (void)ctx;
    return descriptor == KEY_FD ? FACTORY_MODEL_MODE_ALLOWED : -1;
}

static int64_t key_read(void *ctx, int64_t descriptor, void *bytes, size_t len) {
    size_t step = strlen(key_text) - key_at;
    (void)ctx;
    (void)descriptor;
    if (step > len) step = len;
    memcpy(bytes, key_text + key_at, step);
    key_at += step;
    return (int64_t)step;
}

static void key_close(void *ctx, int64_t descriptor) {
    (void)ctx;
    (void)descriptor;
}

static const posix_fs_sys_t fake_fs = {.open_dir = fake_open_dir, .mkdir = fake_mkdir, .close = fake_close};
static const factory_model_sys fake_model = {
    .open_read = key_open, .mode_of = key_mode, .read = key_read, .close = key_close};
static factory_dirs dirs;

static void open_world(const char *key, const char *toolchains) {
    memset(&dirs, 0, sizeof dirs);
    dirs.sys = &fake_fs;
    dirs.root = "/w";
    dirs.key = key;
    dirs.toolchains = toolchains;
    dirs.model.sys = &fake_model;
    made_count = 0;
    opened_count = 0;
    closed_count = 0;
    toolchains_there = true;
    key_text = "a-fake-model-key\n";
}

static void t_each_level_is_made_and_the_last_opened(ctest_t *test) {
    open_world("", "");
    CHECK_EQ_I64(test, factory_dirs_open(&dirs, "briefs/1000", 11u), OPENED_FD);
    CHECK_EQ_U64(test, made_count, 3u);
    CHECK_EQ_STR(test, made[0], "/w");
    CHECK_EQ_STR(test, made[1], "/w/briefs");
    CHECK_EQ_STR(test, made[2], "/w/briefs/1000");
    CHECK_EQ_STR(test, opened, "/w/briefs/1000");
    factory_dirs_close(&dirs, OPENED_FD);
    CHECK_EQ_U64(test, closed_count, 1u);
    made_count = 0;
    CHECK_EQ_I64(test, factory_dirs_open(&dirs, "", 0u), FACTORY_DIRS_FAILED);
    CHECK_EQ_I64(test, factory_dirs_open(&dirs, "/etc", 4u), FACTORY_DIRS_FAILED);
    CHECK_EQ_I64(test, factory_dirs_open(&dirs, dirs.path, sizeof dirs.path), FACTORY_DIRS_FAILED);
    CHECK_EQ_U64(test, made_count, 0u);
}

static void t_a_run_gets_its_cache_and_the_toolchains_place(ctest_t *test) {
    open_world("", "/t/tree");
    CHECK_EQ_I64(test, factory_dirs_open(&dirs, "runs/1000", 9u), OPENED_FD);
    CHECK_EQ_U64(test, made_count, 6u);
    CHECK_EQ_STR(test, made[1], "/w/cache");
    CHECK_EQ_STR(test, made[2], "/w/cache/1000");
    CHECK_EQ_STR(test, made[4], "/w/runs/1000");
    CHECK_EQ_STR(test, made[5], "/w/runs/1000/gate/toolchains/prefetched");
    CHECK_EQ_STR(test, opened, "/w/runs/1000");
    open_world("", "");
    CHECK_EQ_I64(test, factory_dirs_open(&dirs, "runs/1000", 9u), OPENED_FD);
    CHECK_EQ_U64(test, made_count, 5u);
}

static void t_a_start_needs_the_key_file_and_the_toolchains(ctest_t *test) {
    open_world("/k/model.key", "/t/tree");
    CHECK(test, factory_dirs_refusal(&dirs) == NULL);
    CHECK_EQ_U64(test, closed_count, opened_count);
    CHECK_EQ_I64(test, factory_dirs_open(&dirs, "gh", 2u), OPENED_FD);
    toolchains_there = false;
    CHECK_EQ_STR(test, factory_dirs_refusal(&dirs), "factory: FACTORY_TOOLCHAINS must be an existing directory\n");
    CHECK_EQ_I64(test, factory_dirs_open(&dirs, "gh", 2u), FACTORY_DIRS_FAILED);
    toolchains_there = true;
    key_text = "";
    CHECK_EQ_STR(test, factory_dirs_refusal(&dirs), factory_model_text(FACTORY_MODEL_BAD_KEY));
    CHECK_EQ_I64(test, factory_dirs_open(&dirs, "gh", 2u), FACTORY_DIRS_FAILED);
    key_text = NULL;
    CHECK_EQ_STR(test, factory_dirs_refusal(&dirs), factory_model_text(FACTORY_MODEL_UNREADABLE));
    CHECK_EQ_I64(test, factory_dirs_open(&dirs, "gh", 2u), FACTORY_DIRS_FAILED);
    CHECK_EQ_I64(test, factory_dirs_open(&dirs, "runs/1000", 9u), OPENED_FD);
}

CTEST_SUITE("factory_dirs",
            {"each_level_is_made_and_the_last_opened", t_each_level_is_made_and_the_last_opened},
            {"a_run_gets_its_cache_and_the_toolchains_place", t_a_run_gets_its_cache_and_the_toolchains_place},
            {"a_start_needs_the_key_file_and_the_toolchains", t_a_start_needs_the_key_file_and_the_toolchains})
