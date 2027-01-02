#include <fcntl.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "apps/factory/keyfiles/factory_model.h"
#include "ctest/ctest.h"

enum { FAKE_FD = 9, FAKE_STEP = 1000, FAKE_ROOM = 4200, LONG_PATH = 1024, WIDE_MODES = 11, NARROW_MODES = 4, NAME_ROOM = 256 };

static const char model_key[] = "fake-model-key-0123456789abcdef-not-real";
static const char model_line[] = "fake-model-key-0123456789abcdef-not-real\n";
static const char model_hex[] = "66616b652d6d6f64656c2d6b65792d303132333435363738396162636465662d6e6f742d7265616c";
static const char key_path[] = "/srv/factory/secrets/model.key";
static char fake_bytes[FAKE_ROOM];
static size_t fake_len;
static size_t fake_at;
static int64_t fake_mode;
static bool fake_opens_fail;
static bool fake_reads_fail;
static uint32_t fake_opens;
static uint32_t fake_closes;
static cred_index echo;
static factory_model_scratch scratch;
static char path[FACTORY_MODEL_PATH_MAX];
static char long_value[LONG_PATH + 1];

static int64_t fake_open(void *ctx, const char *name) {
    (void)ctx;
    (void)name;
    fake_opens++;
    fake_at = 0;
    return fake_opens_fail ? -1 : FAKE_FD;
}

static int64_t fake_mode_of(void *ctx, int64_t descriptor) {
    (void)ctx;
    return descriptor == FAKE_FD ? fake_mode : -1;
}

static int64_t fake_read(void *ctx, int64_t descriptor, void *bytes, size_t len) {
    size_t step = fake_len - fake_at;
    (void)ctx;
    if (fake_reads_fail || descriptor != FAKE_FD) return -1;
    if (step > len) step = len;
    if (step > FAKE_STEP) step = FAKE_STEP;
    memcpy(bytes, fake_bytes + fake_at, step);
    fake_at += step;
    return (int64_t)step;
}

static void fake_close(void *ctx, int64_t descriptor) {
    (void)ctx;
    (void)descriptor;
    fake_closes++;
}

static const factory_model_sys fake_sys = {
    .open_read = fake_open, .mode_of = fake_mode_of, .read = fake_read, .close = fake_close};
static const factory_model_port fake_port = {.sys = &fake_sys, .ctx = NULL};

static void fake_file(const char *text, int64_t mode) {
    fake_len = strlen(text);
    memcpy(fake_bytes, text, fake_len);
    fake_mode = mode;
    fake_opens_fail = false;
    fake_reads_fail = false;
}

static void fake_fill(size_t len) {
    memset(fake_bytes, 'k', len);
    fake_len = len;
    fake_mode = 0600;
    fake_opens_fail = false;
    fake_reads_fail = false;
}

static factory_model_rc load(void) {
    return factory_model_index(&fake_port, key_path, &echo, &scratch);
}

static bool finds(const char *text) {
    return cred_index_finds(&echo, core_str_from_cstr(text));
}

static void t_no_setting_seals_an_empty_index(ctest_t *test) {
    fake_opens = 0;
    CHECK_EQ_I64(test, factory_model_path((core_str_t){NULL, 0}, path), FACTORY_MODEL_NONE);
    CHECK_EQ_STR(test, path, "");
    CHECK_EQ_I64(test, factory_model_index(&fake_port, path, &echo, &scratch), FACTORY_MODEL_NONE);
    CHECK_EQ_U64(test, echo.state, CRED_INDEX_SEALED);
    CHECK(test, !finds(model_key));
    CHECK_EQ_U64(test, fake_opens, 0u);
}

static void t_a_0600_key_is_indexed_with_its_hex(ctest_t *test) {
    fake_file(model_line, 0600);
    fake_opens = 0;
    fake_closes = 0;
    CHECK_EQ_I64(test, load(), FACTORY_MODEL_OK);
    CHECK_EQ_U64(test, echo.state, CRED_INDEX_SEALED);
    CHECK(test, finds("export KEY=fake-model-key-0123456789abcdef-not-real"));
    CHECK(test, finds(model_hex));
    CHECK(test, finds("66616B652D6D6F64656C2D6B6579"));
    CHECK(test, finds("{\"text\":\"model-ke\"}"));
    CHECK(test, !finds("the agent opened a pull request"));
    CHECK(test, !finds("fake-mo"));
    CHECK_EQ_U64(test, fake_closes, fake_opens);
}

static void t_a_check_reads_the_file_and_keeps_nothing(ctest_t *test) {
    static const factory_model_scratch clean;
    fake_file(model_line, 0600);
    CHECK_EQ_I64(test, factory_model_check(&fake_port, key_path, &scratch), FACTORY_MODEL_OK);
    CHECK_EQ_MEM(test, scratch.key, sizeof scratch.key, clean.key, sizeof clean.key);
    CHECK_EQ_I64(test, factory_model_check(&fake_port, "", &scratch), FACTORY_MODEL_NONE);
    CHECK_EQ_I64(test, factory_model_check(&fake_port, key_path, NULL), FACTORY_MODEL_UNREADABLE);
    fake_file("", 0600);
    CHECK_EQ_I64(test, factory_model_check(&fake_port, key_path, &scratch), FACTORY_MODEL_BAD_KEY);
    fake_file(model_line, 0644);
    CHECK_EQ_I64(test, factory_model_check(&fake_port, key_path, &scratch), FACTORY_MODEL_WIDE);
}

static void t_a_login_file_is_never_read(ctest_t *test) {
    fake_file("", 0600);
    fake_reads_fail = true;
    CHECK_EQ_I64(test, factory_model_login(&fake_port, key_path), FACTORY_MODEL_OK);
    CHECK_EQ_I64(test, factory_model_login(&fake_port, ""), FACTORY_MODEL_NONE);
    CHECK_EQ_I64(test, factory_model_login(NULL, key_path), FACTORY_MODEL_UNREADABLE);
    fake_file(model_line, 0640);
    CHECK_EQ_I64(test, factory_model_login(&fake_port, key_path), FACTORY_MODEL_WIDE);
    fake_file(model_line, -1);
    CHECK_EQ_I64(test, factory_model_login(&fake_port, key_path), FACTORY_MODEL_UNREADABLE);
    fake_file(model_line, 0600);
    fake_opens_fail = true;
    CHECK_EQ_I64(test, factory_model_login(&fake_port, key_path), FACTORY_MODEL_UNREADABLE);
}

static void t_a_mode_wider_than_0600_refuses_and_fails_closed(ctest_t *test) {
    static const int64_t wide[WIDE_MODES] = {0640, 0644, 0604, 0606, 0660, 0666, 0700, 0601, 0610, 04600, 01600};
    static const int64_t narrow[NARROW_MODES] = {0600, 0400, 0200, 0};
    for (size_t index = 0; index < WIDE_MODES; index++) {
        fake_file(model_key, wide[index]);
        CHECK_EQ_I64(test, load(), FACTORY_MODEL_WIDE);
        CHECK_EQ_U64(test, echo.state, CRED_INDEX_OPEN);
        CHECK(test, finds("anything at all"));
    }
    for (size_t index = 0; index < NARROW_MODES; index++) {
        fake_file(model_key, narrow[index]);
        CHECK_EQ_I64(test, load(), FACTORY_MODEL_OK);
    }
}

static void t_unreadable_files_are_refused(ctest_t *test) {
    fake_opens = 0;
    fake_closes = 0;
    fake_file(model_key, 0600);
    fake_opens_fail = true;
    CHECK_EQ_I64(test, load(), FACTORY_MODEL_UNREADABLE);
    fake_file(model_key, -1);
    CHECK_EQ_I64(test, load(), FACTORY_MODEL_UNREADABLE);
    fake_file(model_key, 0600);
    fake_reads_fail = true;
    CHECK_EQ_I64(test, load(), FACTORY_MODEL_UNREADABLE);
    CHECK_EQ_U64(test, echo.state, CRED_INDEX_OPEN);
    CHECK_EQ_U64(test, fake_closes + 1u, fake_opens);
}

static void t_bad_keys_are_refused(ctest_t *test) {
    static const char *const bad[] = {"1234567", "", "\n", "fake model key with spaces", "fake-model-key\n\n"};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        fake_file(bad[index], 0600);
        CHECK_EQ_I64(test, load(), FACTORY_MODEL_BAD_KEY);
    }
    fake_file("12345678", 0600);
    CHECK_EQ_I64(test, load(), FACTORY_MODEL_OK);
    fake_fill(FACTORY_MODEL_KEY_MAX);
    CHECK_EQ_I64(test, load(), FACTORY_MODEL_OK);
    fake_fill(FACTORY_MODEL_KEY_MAX + 1u);
    CHECK_EQ_I64(test, load(), FACTORY_MODEL_BAD_KEY);
    fake_fill(FACTORY_MODEL_KEY_MAX + 1u);
    fake_bytes[FACTORY_MODEL_KEY_MAX] = '\n';
    CHECK_EQ_I64(test, load(), FACTORY_MODEL_OK);
    fake_fill(FAKE_ROOM);
    CHECK_EQ_I64(test, load(), FACTORY_MODEL_BAD_KEY);
}

static void t_paths_are_checked(ctest_t *test) {
    static const char *const bad[] = {"data/model.key", "/data/a:b", "/data/a,b", "/data/a b"};
    CHECK_EQ_I64(test, factory_model_path(core_str_from_cstr(key_path), path), FACTORY_MODEL_OK);
    CHECK_EQ_STR(test, path, key_path);
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK_EQ_I64(test, factory_model_path(core_str_from_cstr(bad[index]), path), FACTORY_MODEL_BAD_PATH);
        CHECK_EQ_STR(test, path, "");
    }
    memset(long_value, 'a', LONG_PATH);
    long_value[0] = '/';
    CHECK_EQ_I64(test, factory_model_path((core_str_t){long_value, LONG_PATH - 1u}, path), FACTORY_MODEL_OK);
    CHECK_EQ_I64(test, factory_model_path((core_str_t){long_value, LONG_PATH}, path), FACTORY_MODEL_BAD_PATH);
    CHECK_EQ_I64(test, factory_model_path((core_str_t){long_value, 0u}, path), FACTORY_MODEL_NONE);
}

static void t_the_texts_name_no_value(ctest_t *test) {
    CHECK_EQ_STR(test, factory_model_text(FACTORY_MODEL_OK), "");
    CHECK_EQ_STR(test, factory_model_text(FACTORY_MODEL_NONE), "");
    CHECK_EQ_STR(test, factory_model_text(FACTORY_MODEL_BAD_PATH),
                 "FACTORY_MODEL_KEY_FILE must be an absolute path of printable bytes without : or ,\n");
    CHECK_EQ_STR(test, factory_model_text(FACTORY_MODEL_UNREADABLE),
                 "cannot read the model key file: it must be a regular file the factory can open\n");
    CHECK_EQ_STR(test, factory_model_text(FACTORY_MODEL_WIDE), "the model key file must have mode 0600 or narrower\n");
    CHECK_EQ_STR(test, factory_model_text(FACTORY_MODEL_BAD_KEY),
                 "the model key file must hold 8 to 4096 printable bytes and at most one line feed\n");
    CHECK_EQ_STR(test, factory_model_text((factory_model_rc)99), "");
}

static void t_a_real_file_is_read_by_its_mode(ctest_t *test) {
    const char *base = getenv("TMPDIR");
    char name[NAME_ROOM];
    factory_model_port real = {.sys = &factory_model_sys_libc, .ctx = NULL};
    int descriptor;
    (void)snprintf(name, sizeof name, "%s/factory-model-%lld", base != NULL ? base : "/tmp", (long long)getpid());
    descriptor = open(name, O_WRONLY | O_CREAT | O_EXCL, 0600);
    CHECK(test, descriptor >= 0);
    if (descriptor < 0) return;
    CHECK_EQ_I64(test, write(descriptor, model_line, sizeof model_line - 1u), (int64_t)(sizeof model_line - 1u));
    (void)close(descriptor);
    CHECK_EQ_I64(test, chmod(name, 0644), 0);
    CHECK_EQ_I64(test, factory_model_index(&real, name, &echo, &scratch), FACTORY_MODEL_WIDE);
    CHECK_EQ_I64(test, chmod(name, 0600), 0);
    CHECK_EQ_I64(test, factory_model_index(&real, name, &echo, &scratch), FACTORY_MODEL_OK);
    CHECK(test, finds("fake-model-key"));
    (void)unlink(name);
    CHECK_EQ_I64(test, factory_model_index(&real, name, &echo, &scratch), FACTORY_MODEL_UNREADABLE);
    CHECK_EQ_I64(test, factory_model_index(&real, "/tmp", &echo, &scratch), FACTORY_MODEL_UNREADABLE);
}

CTEST_SUITE("factory_model",
            {"no_setting_seals_an_empty_index", t_no_setting_seals_an_empty_index},
            {"a_0600_key_is_indexed_with_its_hex", t_a_0600_key_is_indexed_with_its_hex},
            {"a_check_reads_the_file_and_keeps_nothing", t_a_check_reads_the_file_and_keeps_nothing},
            {"a_login_file_is_never_read", t_a_login_file_is_never_read},
            {"a_mode_wider_than_0600_refuses_and_fails_closed", t_a_mode_wider_than_0600_refuses_and_fails_closed},
            {"unreadable_files_are_refused", t_unreadable_files_are_refused},
            {"bad_keys_are_refused", t_bad_keys_are_refused},
            {"paths_are_checked", t_paths_are_checked},
            {"the_texts_name_no_value", t_the_texts_name_no_value},
            {"a_real_file_is_read_by_its_mode", t_a_real_file_is_read_by_its_mode})
