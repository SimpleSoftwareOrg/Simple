#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/leaks/leaks_rules.h"
#include "apps/factory/leaks/leaks_said.h"
#include "apps/factory/leaks/leaks_scan.h"
#include "apps/factory/keyfiles/factory_leaks.h"
#include "ctest/ctest.h"

enum { FILES = 3, FAKE_FD = 5, WHOLE = 0, SMALL_STEP = 100, LONG_PATH = 300 };

typedef enum { AS_IT_IS = 0, NOT_THERE, ONE_BYTE_LESS, ONE_BYTE_MORE, ONE_BYTE_OTHER, READ_FAILS } fake_state;

typedef struct fake_file {
    const char *path;
    const unsigned char *bytes;
    size_t len;
    fake_state state;
} fake_file;

static fake_file files[FILES];
static size_t opened_at;
static size_t read_at;
static size_t step_max;
static uint32_t open_now;

static int64_t fake_open(void *ctx, const char *path) {
    (void)ctx;
    for (size_t index = 0; index < FILES; index++) {
        if (strcmp(files[index].path, path) != 0 || files[index].state == NOT_THERE) continue;
        opened_at = index;
        read_at = 0;
        open_now++;
        return FAKE_FD;
    }
    return -1;
}

static int64_t fake_mode(void *ctx, int64_t descriptor) {
    (void)ctx;
    return descriptor == FAKE_FD ? FACTORY_MODEL_MODE_ALLOWED : -1;
}

static size_t length_of(const fake_file *file) {
    if (file->state == ONE_BYTE_LESS) return file->len - 1u;
    return file->state == ONE_BYTE_MORE ? file->len + 1u : file->len;
}

static int64_t fake_read(void *ctx, int64_t descriptor, void *bytes, size_t len) {
    const fake_file *file = &files[opened_at];
    unsigned char *into = bytes;
    size_t count = 0;
    (void)ctx;
    if (descriptor != FAKE_FD || file->state == READ_FAILS) return -1;
    while (count < len && read_at < length_of(file) && (step_max == WHOLE || count < step_max)) {
        into[count] = read_at < file->len ? file->bytes[read_at] : (unsigned char)'\n';
        if (file->state == ONE_BYTE_OTHER && read_at == file->len / 2u) into[count] ^= 1u;
        count++;
        read_at++;
    }
    return (int64_t)count;
}

static void fake_close(void *ctx, int64_t descriptor) {
    (void)ctx;
    if (descriptor == FAKE_FD) open_now--;
}

static const factory_model_sys fake_sys = {
    .open_read = fake_open, .mode_of = fake_mode, .read = fake_read, .close = fake_close};
static const factory_model_port port = {.sys = &fake_sys};

static void place_files(void) {
    files[0] = (fake_file){"/s/factory-scan", factory_leaks_scan, factory_leaks_scan_len, AS_IT_IS};
    files[1] = (fake_file){"/s/factory-said", factory_leaks_said, factory_leaks_said_len, AS_IT_IS};
    files[2] = (fake_file){"/s/leaks.toml", factory_leaks_rules, factory_leaks_rules_len, AS_IT_IS};
    step_max = WHOLE;
    open_now = 0;
}

static bool refused(const char *scan) {
    const char *refusal = factory_leaks_refusal(&port, scan);
    return refusal != NULL && strstr(refusal, "FACTORY_SCAN_FILE must be the factory-scan of apps/factory/leaks") != NULL && open_now == 0u;
}

static void t_the_scan_of_this_build_is_taken(ctest_t *test) {
    place_files();
    CHECK(test, factory_leaks_refusal(&port, "/s/factory-scan") == NULL);
    step_max = SMALL_STEP;
    CHECK(test, factory_leaks_refusal(&port, "/s/factory-scan") == NULL);
    CHECK_EQ_U64(test, open_now, 0u);
}

static void t_any_other_file_is_refused(ctest_t *test) {
    static const fake_state states[] = {NOT_THERE, ONE_BYTE_LESS, ONE_BYTE_MORE, ONE_BYTE_OTHER, READ_FAILS};
    for (size_t index = 0; index < FILES; index++) {
        for (size_t state = 0; state < sizeof states / sizeof states[0]; state++) {
            place_files();
            files[index].state = states[state];
            CHECK(test, refused("/s/factory-scan"));
        }
    }
}

static void t_any_other_path_is_refused(ctest_t *test) {
    static char path[LONG_PATH];
    place_files();
    CHECK(test, refused(NULL));
    CHECK(test, refused(""));
    CHECK(test, refused("factory-scan"));
    CHECK(test, refused("/s/"));
    CHECK(test, refused("/s/other-scan"));
    CHECK(test, refused("/t/factory-scan"));
    memset(path, '/', sizeof path - 1u);
    CHECK(test, refused(path));
    CHECK(test, factory_leaks_refusal(NULL, "/s/factory-scan") != NULL);
}

CTEST_SUITE("factory_leaks",
            {"the_scan_of_this_build_is_taken", t_the_scan_of_this_build_is_taken},
            {"any_other_file_is_refused", t_any_other_file_is_refused},
            {"any_other_path_is_refused", t_any_other_path_is_refused})
