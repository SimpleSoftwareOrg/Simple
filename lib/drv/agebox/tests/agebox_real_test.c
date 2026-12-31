#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/agebox/agebox.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/io/posix_clock/posix_clock.h"
#include "lib/io/posix_flock/posix_flock.h"

enum {
    AGEBOX_REAL_DATA_BYTES = 69848,
    AGEBOX_REAL_KEYS = 4
};

static uint64_t agebox_real_most;
static pproc_sys_t agebox_real_sys;
static posix_clock_t agebox_real_clock;
static agebox agebox_real_box;
static unsigned char agebox_real_program[AGEBOX_PROGRAM_BYTES];
static unsigned char agebox_real_data[AGEBOX_REAL_DATA_BYTES];
static unsigned char agebox_real_locked[AGEBOX_LOCKED_BYTES];
static unsigned char agebox_real_clear[AGEBOX_CLEAR_BYTES];
static char agebox_real_pubs[AGEBOX_REAL_KEYS][AGEBOX_OPENER_BYTES + 1];
static char agebox_real_paths[6][AGEBOX_PATH_BYTES];
static core_str_t agebox_real_rows[AGEBOX_OPENERS];
static uint8_t agebox_real_digest[AGEBOX_DIGEST_BYTES];

static int64_t agebox_real_wait(void *context, int64_t pid, int32_t options, pproc_wait_t *out) {
    int64_t gone = pproc_sys_libc.wait4(context, pid, options, out);
    if (gone > 0) {
        agebox_real_most = out->max_rss_bytes;
    }
    return gone;
}

static const char *trial_folder(ctest_t *test) {
    const char *folder = getenv("AGEBOX_TRIAL");
    if (folder == NULL) {
        (void)fprintf(stderr, "SKIPPED: AGEBOX_TRIAL names no folder with the program age\n");
        CHECK(test, folder == NULL);
    }
    return folder;
}

static size_t read_whole_file(const char *path, void *out, size_t cap) {
    FILE *stream = fopen(path, "rb");
    size_t len;
    if (stream == NULL) {
        return 0;
    }
    len = fread(out, 1, cap, stream);
    (void)fclose(stream);
    return len;
}

static bool join_path(char out[AGEBOX_PATH_BYTES], const char *base, const char *name) {
    int written = snprintf(out, AGEBOX_PATH_BYTES, "%s/%s", base, name);
    return written > 0 && (size_t)written < AGEBOX_PATH_BYTES;
}

static bool load_pub(char out[AGEBOX_OPENER_BYTES + 1], const char *folder, const char *name) {
    size_t len;
    core_str_t trimmed;
    if (!join_path(agebox_real_paths[3], folder, name)) {
        return false;
    }
    len = read_whole_file(agebox_real_paths[3], out, AGEBOX_OPENER_BYTES);
    trimmed = core_str_trim((core_str_t){out, len});
    if (trimmed.len == 0u || trimmed.ptr != out) {
        return false;
    }
    out[trimmed.len] = '\0';
    return true;
}

static void real_pause(void *context, uint64_t milliseconds) {
    pflock_sys_libc.pause(context, milliseconds);
}

static const agebox_pause_ops real_pause_ops = {real_pause};

static bool setup_real_box(const char *folder, const char *key_name) {
    agebox_config config;
    size_t program_len;
    agebox_real_sys = pproc_sys_libc;
    agebox_real_sys.wait4 = agebox_real_wait;
    if (!posix_clock_init_real(&agebox_real_clock)) {
        return false;
    }
    if (!join_path(agebox_real_paths[0], folder, "age") || !join_path(agebox_real_paths[1], folder, key_name) ||
        !join_path(agebox_real_paths[2], folder, "empty")) {
        return false;
    }
    program_len = read_whole_file(agebox_real_paths[0], agebox_real_program, sizeof agebox_real_program);
    if (program_len == 0u || !sha256_of(agebox_real_program, program_len, agebox_real_digest)) {
        return false;
    }
    config = (agebox_config){
        .sys = &agebox_real_sys,
        .sys_context = NULL,
        .clock = posix_clock_port(&agebox_real_clock),
        .pause = &real_pause_ops,
        .pause_context = NULL,
        .program = agebox_real_paths[0],
        .own_opener = agebox_real_paths[1],
        .folder = agebox_real_paths[2],
    };
    memcpy(config.digest, agebox_real_digest, sizeof config.digest);
    return agebox_init(&agebox_real_box, &config) == AGEBOX_OK;
}

static bool load_all_pubs(const char *folder) {
    static const char *const names[AGEBOX_REAL_KEYS] = {"one.pub", "two.pub", "three.pub", "four.pub"};
    for (size_t index = 0; index < AGEBOX_REAL_KEYS; index++) {
        if (!load_pub(agebox_real_pubs[index], folder, names[index])) {
            return false;
        }
        agebox_real_rows[index] = core_str_from_cstr(agebox_real_pubs[index]);
    }
    for (size_t index = 0; index < sizeof agebox_real_data; index++) {
        agebox_real_data[index] = (unsigned char)('a' + (index % 26u));
    }
    return true;
}

static bool room_all_zero(const void *bytes, size_t len) {
    const unsigned char *cursor = bytes;
    for (size_t index = 0; index < len; index++) {
        if (cursor[index] != 0u) {
            return false;
        }
    }
    return true;
}

static void t_locked_for_three_each_one_opens(ctest_t *test) {
    static const char *const keys[3] = {"one.key", "two.key", "three.key"};
    const char *folder = trial_folder(test);
    agebox_openers openers = {agebox_real_rows, 3};
    agebox_room locked = {agebox_real_locked, sizeof agebox_real_locked, 0};
    if (folder == NULL) {
        return;
    }
    CHECK(test, load_all_pubs(folder) && setup_real_box(folder, "one.key"));
    CHECK_EQ_I64(test, agebox_lock(&agebox_real_box, (core_str_t){(const char *)agebox_real_data, sizeof agebox_real_data}, &openers, &locked),
                 AGEBOX_OK);
    for (size_t index = 0; index < 3u; index++) {
        agebox_room clear = {agebox_real_clear, sizeof agebox_real_clear, 0};
        CHECK(test, setup_real_box(folder, keys[index]));
        CHECK_EQ_I64(test, agebox_open(&agebox_real_box, (core_str_t){(const char *)locked.bytes, locked.len}, &clear), AGEBOX_OK);
        CHECK_EQ_MEM(test, clear.bytes, clear.len, agebox_real_data, sizeof agebox_real_data);
    }
}

static void t_a_fourth_does_not(ctest_t *test) {
    const char *folder = trial_folder(test);
    agebox_openers openers = {agebox_real_rows, 3};
    agebox_room locked = {agebox_real_locked, sizeof agebox_real_locked, 0};
    agebox_room clear = {agebox_real_clear, sizeof agebox_real_clear, 0};
    if (folder == NULL) {
        return;
    }
    CHECK(test, load_all_pubs(folder) && setup_real_box(folder, "four.key"));
    CHECK_EQ_I64(test, agebox_lock(&agebox_real_box, (core_str_t){(const char *)agebox_real_data, sizeof agebox_real_data}, &openers, &locked),
                 AGEBOX_OK);
    memset(agebox_real_clear, 0, sizeof agebox_real_clear);
    CHECK_EQ_I64(test, agebox_open(&agebox_real_box, (core_str_t){(const char *)locked.bytes, locked.len}, &clear), AGEBOX_REFUSED);
    CHECK(test, room_all_zero(agebox_real_clear, sizeof agebox_real_clear));
}

static void t_one_changed_byte_does_not_open(ctest_t *test) {
    const char *folder = trial_folder(test);
    agebox_openers openers = {agebox_real_rows, 3};
    agebox_room locked = {agebox_real_locked, sizeof agebox_real_locked, 0};
    size_t places[3];
    if (folder == NULL) {
        return;
    }
    CHECK(test, load_all_pubs(folder) && setup_real_box(folder, "one.key"));
    CHECK_EQ_I64(test, agebox_lock(&agebox_real_box, (core_str_t){(const char *)agebox_real_data, sizeof agebox_real_data}, &openers, &locked),
                 AGEBOX_OK);
    places[0] = 22u;
    places[1] = locked.len / 2u;
    places[2] = locked.len - 1u;
    for (size_t index = 0; index < 3u; index++) {
        agebox_room clear = {agebox_real_clear, sizeof agebox_real_clear, 0};
        memset(agebox_real_clear, 0, sizeof agebox_real_clear);
        locked.bytes[places[index]] ^= 1u;
        CHECK(test, agebox_open(&agebox_real_box, (core_str_t){(const char *)locked.bytes, locked.len}, &clear) != AGEBOX_OK);
        CHECK(test, room_all_zero(agebox_real_clear, sizeof agebox_real_clear));
        locked.bytes[places[index]] ^= 1u;
    }
    memset(agebox_real_clear, 0, sizeof agebox_real_clear);
    {
        agebox_room clear = {agebox_real_clear, sizeof agebox_real_clear, 0};
        CHECK(test, agebox_open(&agebox_real_box, (core_str_t){(const char *)locked.bytes, locked.len - 1u}, &clear) != AGEBOX_OK);
    }
    CHECK(test, room_all_zero(agebox_real_clear, sizeof agebox_real_clear));
}

static void t_nothing_lies_in_the_folder(ctest_t *test) {
    const char *folder = trial_folder(test);
    DIR *stream;
    struct dirent *entry;
    uint32_t seen = 0;
    if (folder == NULL) {
        return;
    }
    CHECK(test, join_path(agebox_real_paths[2], folder, "empty"));
    stream = opendir(agebox_real_paths[2]);
    CHECK(test, stream != NULL);
    while (stream != NULL && (entry = readdir(stream)) != NULL) {
        if (strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0) {
            seen++;
        }
    }
    if (stream != NULL) {
        (void)closedir(stream);
    }
    CHECK_EQ_U64(test, seen, 0);
}

static void measure_lock(ctest_t *test, uint32_t count) {
    ports_clock_t clock = posix_clock_port(&agebox_real_clock);
    agebox_openers openers = {agebox_real_rows, count};
    agebox_room locked = {agebox_real_locked, sizeof agebox_real_locked, 0};
    uint64_t start_ms;
    uint64_t end_ms;
    for (uint32_t index = 0; index < count; index++) {
        agebox_real_rows[index] = core_str_from_cstr(agebox_real_pubs[index % AGEBOX_REAL_KEYS]);
    }
    agebox_real_most = 0;
    start_ms = clock.ops->now_ms(clock.ctx);
    CHECK_EQ_I64(test, agebox_lock(&agebox_real_box, (core_str_t){(const char *)agebox_real_data, sizeof agebox_real_data}, &openers, &locked),
                 AGEBOX_OK);
    end_ms = clock.ops->now_ms(clock.ctx);
    CHECK(test, agebox_real_most > 0u);
    (void)fprintf(stderr, "openers=%u time_ms=%llu rss_bytes=%llu locked_len=%zu\n", count, (unsigned long long)(end_ms - start_ms),
                  (unsigned long long)agebox_real_most, locked.len);
}

static void t_figures(ctest_t *test) {
    const char *folder = trial_folder(test);
    if (folder == NULL) {
        return;
    }
    CHECK(test, load_all_pubs(folder) && setup_real_box(folder, "one.key"));
    measure_lock(test, 4);
    measure_lock(test, 32);
}

CTEST_SUITE("agebox_real",
            {"locked_for_three_each_one_opens", t_locked_for_three_each_one_opens},
            {"a_fourth_does_not", t_a_fourth_does_not},
            {"one_changed_byte_does_not_open", t_one_changed_byte_does_not_open},
            {"nothing_lies_in_the_folder", t_nothing_lies_in_the_folder},
            {"figures", t_figures})
