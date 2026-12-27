#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/leaks/leaks_rules.h"
#include "apps/factory/leaks/leaks_said.h"
#include "apps/factory/leaks/leaks_scan.h"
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
static size_t key_len;
static size_t key_at;
static const char *reading;
static bool rules_changed;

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

static bool serve(const void *bytes, size_t len) {
    reading = (const char *)bytes;
    key_len = len;
    return true;
}

static bool leaks_open(const char *path) {
    if (strcmp(path, "/s/factory-scan") == 0) return serve(factory_leaks_scan, factory_leaks_scan_len);
    if (strcmp(path, "/s/factory-said") == 0) return serve(factory_leaks_said, factory_leaks_said_len);
    if (strcmp(path, "/s/leaks.toml") != 0) return false;
    return serve(factory_leaks_rules, factory_leaks_rules_len - (rules_changed ? 1u : 0u));
}

static int64_t key_open(void *ctx, const char *path) {
    (void)ctx;
    key_at = 0;
    if (leaks_open(path)) return KEY_FD;
    reading = key_text;
    key_len = key_text == NULL ? 0u : strlen(key_text);
    return key_text != NULL && strcmp(path, "/k/model.key") == 0 ? KEY_FD : -1;
}

static int64_t key_mode_now = FACTORY_MODEL_MODE_ALLOWED;

static int64_t key_mode(void *ctx, int64_t descriptor) {
    (void)ctx;
    return descriptor == KEY_FD ? key_mode_now : -1;
}

static int64_t key_read(void *ctx, int64_t descriptor, void *bytes, size_t len) {
    size_t step = key_len - key_at;
    (void)ctx;
    (void)descriptor;
    if (step > len) step = len;
    memcpy(bytes, reading + key_at, step);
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
    dirs.scan = "/s/factory-scan";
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
    open_world("", "");
    dirs.other_tools = true;
    CHECK_EQ_I64(test, factory_dirs_open(&dirs, "runs/1000", 9u), OPENED_FD);
    CHECK_EQ_STR(test, made[5], "/w/runs/1000/gate/toolchains/prefetched");
    dirs.other_tools = false;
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

static void t_a_start_needs_the_login_file(ctest_t *test) {
    open_world("/k/model.key", "");
    dirs.login = true;
    key_text = "not a key, and never read";
    CHECK(test, factory_dirs_refusal(&dirs) == NULL);
    CHECK_EQ_I64(test, factory_dirs_open(&dirs, "gh", 2u), OPENED_FD);
    key_mode_now = 0644;
    CHECK_EQ_STR(test, factory_dirs_refusal(&dirs), "factory: agy's login file must have mode 0600 or narrower\n");
    CHECK_EQ_I64(test, factory_dirs_open(&dirs, "gh", 2u), FACTORY_DIRS_FAILED);
    key_mode_now = FACTORY_MODEL_MODE_ALLOWED;
    key_text = NULL;
    CHECK_EQ_STR(test, factory_dirs_refusal(&dirs), "factory: agy's login file cannot be read: sign in with agy again\n");
    CHECK_EQ_I64(test, factory_dirs_open(&dirs, "gh", 2u), FACTORY_DIRS_FAILED);
}

static void check_changed_scan(ctest_t *test, bool login) {
    open_world("/k/model.key", "");
    dirs.login = login;
    CHECK_EQ_I64(test, factory_dirs_open(&dirs, "gh", 2u), OPENED_FD);
    rules_changed = true;
    CHECK(test, factory_leaks_refusal(&dirs.model, dirs.scan) != NULL);
    CHECK_EQ_STR(test, factory_dirs_refusal(&dirs), factory_leaks_refusal(&dirs.model, dirs.scan));
    CHECK_EQ_I64(test, factory_dirs_open(&dirs, "gh", 2u), FACTORY_DIRS_FAILED);
    rules_changed = false;
    CHECK_EQ_I64(test, factory_dirs_open(&dirs, "gh", 2u), OPENED_FD);
}

static void t_a_scan_that_changed_ends_the_next_run(ctest_t *test) {
    check_changed_scan(test, true);
    check_changed_scan(test, false);
}

static void t_the_scan_for_the_key_alone_is_refused_by_name(ctest_t *test) {
    const char *refusal;
    open_world("/k/model.key", "");
    dirs.scan = "/k/factory-scan";
    refusal = factory_dirs_refusal(&dirs);
    CHECK(test, refusal != NULL && strstr(refusal, "FACTORY_SCAN_FILE") != NULL);
    CHECK(test, refusal != NULL && strstr(refusal, "as factory-scan-key (apps/factory/leaks/README.md)") != NULL);
    CHECK_EQ_I64(test, factory_dirs_open(&dirs, "gh", 2u), FACTORY_DIRS_FAILED);
    dirs.key = "";
    CHECK(test, factory_dirs_refusal(&dirs) == NULL);
    dirs.key = NULL;
    CHECK(test, factory_dirs_refusal(&dirs) == NULL);
}

CTEST_SUITE("factory_dirs",
            {"each_level_is_made_and_the_last_opened", t_each_level_is_made_and_the_last_opened},
            {"a_run_gets_its_cache_and_the_toolchains_place", t_a_run_gets_its_cache_and_the_toolchains_place},
            {"a_start_needs_the_login_file", t_a_start_needs_the_login_file},
            {"a_scan_that_changed_ends_the_next_run", t_a_scan_that_changed_ends_the_next_run},
            {"the_scan_for_the_key_alone_is_refused_by_name", t_the_scan_for_the_key_alone_is_refused_by_name},
            {"a_start_needs_the_key_file_and_the_toolchains", t_a_start_needs_the_key_file_and_the_toolchains})
