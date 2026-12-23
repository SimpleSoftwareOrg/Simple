#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/guest/guest_launch/guest_launch.h"

static guest_launch_settings guest_launch_refuse_valid(void) {
    return (guest_launch_settings){
        .texts = {
            [GUEST_LAUNCH_NAME] = "kiosk-guest",
            [GUEST_LAUNCH_KERNEL] = "/fixture/image/vmlinuz",
            [GUEST_LAUNCH_INITRD] = "/fixture/image/initrd.img",
            [GUEST_LAUNCH_IMAGE] = "/fixture/image/system.qcow2",
            [GUEST_LAUNCH_PROFILE] = "/fixture/profile.qcow2",
            [GUEST_LAUNCH_PROFILE_KEY] = "/fixture/profile.key",
            [GUEST_LAUNCH_FILTER_SOCKET] = "/fixture/filter/socket/filter.sock",
            [GUEST_LAUNCH_RUN_FOLDER] = "/fixture/run",
            [GUEST_LAUNCH_SHARED_FOLDER] = "/fixture/run/media",
            [GUEST_LAUNCH_READER_SOCKET] = "/fixture/run/read.sock",
            [GUEST_LAUNCH_MONITOR_SOCKET] = "/fixture/run/qmp.sock",
            [GUEST_LAUNCH_CONSOLE_SOCKET] = "/fixture/run/vnc.sock",
        },
        .memory_mib = 3072u,
        .cpu_count = 4u,
    };
}

static void guest_launch_refuse_expect(ctest_t *test, const guest_launch_settings *settings,
                                       uint32_t expected) {
    static char buffer[65536];
    uint32_t count = 77u;
    memset(buffer, 0x5a, 64u);
    CHECK_EQ_U64(test, guest_launch_build(settings, buffer, 65536u, &count), expected);
    CHECK_EQ_U64(test, count, 0u);
    CHECK_EQ_U64(test, (unsigned char)buffer[0], 0x5au);
    CHECK_EQ_U64(test, (unsigned char)buffer[63], 0x5au);
}

static void guest_launch_refuse_expect_ok(ctest_t *test, const guest_launch_settings *settings) {
    static char buffer[65536];
    uint32_t count = 0u;
    CHECK_EQ_U64(test, guest_launch_build(settings, buffer, 65536u, &count), 0u);
    CHECK_EQ_U64(test, count, 59u);
}

static void guest_launch_refuse_fill_path(char *out, uint32_t length) {
    out[0] = '/';
    for (uint32_t index = 1u; index < length; index++) out[index] = 'a';
    out[length] = '\0';
}

static void guest_launch_refuse_fill_char(char *out, uint32_t length, char value) {
    for (uint32_t index = 0u; index < length; index++) out[index] = value;
    out[length] = '\0';
}

static void guest_launch_refuse_text(ctest_t *test, uint32_t field, const char *text, uint32_t expected) {
    guest_launch_settings settings = guest_launch_refuse_valid();
    settings.texts[field] = text;
    CHECK_EQ_U64(test, guest_launch_text_status(field, text), expected);
    if (expected == 0u) guest_launch_refuse_expect_ok(test, &settings);
    else guest_launch_refuse_expect(test, &settings, expected);
}

static void guest_launch_refuse_text_in_all(ctest_t *test, uint32_t field, const char *text, uint32_t expected) {
    guest_launch_settings settings = guest_launch_refuse_valid();
    settings.texts[field] = text;
    CHECK_EQ_U64(test, guest_launch_text_status(field, text), 0u);
    if (expected == 0u) guest_launch_refuse_expect_ok(test, &settings);
    else guest_launch_refuse_expect(test, &settings, expected);
}

static void guest_launch_refuse_bad_path(ctest_t *test, const char *path, uint32_t expected) {
    for (uint32_t field = GUEST_LAUNCH_KERNEL; field < GUEST_LAUNCH_TEXT_COUNT; field++) {
        guest_launch_refuse_text(test, field, path, expected);
    }
}

static uint32_t guest_launch_refuse_limit(uint32_t field) {
    if (field == GUEST_LAUNCH_RUN_FOLDER) return 97u;
    return field == GUEST_LAUNCH_FILTER_SOCKET || field >= GUEST_LAUNCH_READER_SOCKET ? 107u : 256u;
}

static void t_guest_launch_path_sizes_pinned(ctest_t *test) {
    char path[300];
    for (uint32_t field = GUEST_LAUNCH_KERNEL; field < GUEST_LAUNCH_TEXT_COUNT; field++) {
        uint32_t limit = guest_launch_refuse_limit(field);
        guest_launch_refuse_fill_path(path, limit);
        guest_launch_refuse_text(test, field, path, 0u);
        guest_launch_refuse_fill_path(path, limit + 1u);
        guest_launch_refuse_text(test, field, path, 3u);
    }
}

static void t_guest_launch_paths_refuse_bad_form(ctest_t *test) {
    guest_launch_refuse_bad_path(test, "fixture/disk.img", 2u);
    guest_launch_refuse_bad_path(test, "", 2u);
    guest_launch_refuse_bad_path(test, "/fixture/bad\tpath", 4u);
    guest_launch_refuse_bad_path(test, "/fixture/bad\x7fpath", 4u);
    guest_launch_refuse_bad_path(test, "/fixture/bad,path", 5u);
    guest_launch_refuse_bad_path(test, "/fixture/../disk.img", 6u);
    guest_launch_refuse_bad_path(test, "/fixture/..", 6u);
    guest_launch_refuse_bad_path(test, "/../disk.img", 6u);
}

static void t_guest_launch_missing_texts_refused(ctest_t *test) {
    guest_launch_refuse_text(test, GUEST_LAUNCH_NAME, NULL, 9u);
    guest_launch_refuse_text(test, GUEST_LAUNCH_KERNEL, NULL, 2u);
    for (uint32_t field = GUEST_LAUNCH_IMAGE; field < GUEST_LAUNCH_TEXT_COUNT; field++) {
        guest_launch_refuse_text(test, field, NULL, 2u);
    }
    CHECK_EQ_U64(test, guest_launch_text_status(GUEST_LAUNCH_TEXT_COUNT, "/fixture"), 1u);
}

static void t_guest_launch_filter_path_is_plain(ctest_t *test) {
    static const char *const refused[] = {
        "/fixture/a b", "/fixture/a;b", "/fixture/a$b", "/fixture/a'b", "/fixture/a\"b", "/fixture/a\\b",
        "/fixture/a|b", "/fixture/a&b", "/fixture/a:b", "/fixture/a=b", "/fixture/a!b", "/fixture/a~b", "/fixture/\xc3\xa9",
    };
    for (uint32_t index = 0u; index < sizeof refused / sizeof refused[0]; index++) {
        guest_launch_refuse_text(test, GUEST_LAUNCH_FILTER_SOCKET, refused[index], 10u);
        guest_launch_refuse_text(test, GUEST_LAUNCH_IMAGE, refused[index], 0u);
    }
    guest_launch_refuse_text(test, GUEST_LAUNCH_FILTER_SOCKET, "/Az09/a-b_c.d/filter.sock", 0u);
}

static void t_guest_launch_paths_allow_dotdot_lookalikes(ctest_t *test) {
    guest_launch_refuse_text(test, GUEST_LAUNCH_IMAGE, "/fixture/a..b/.../file", 0u);
}

static void t_guest_launch_memory_limits_pinned(ctest_t *test) {
    guest_launch_settings settings = guest_launch_refuse_valid();
    settings.memory_mib = 1024u;
    guest_launch_refuse_expect_ok(test, &settings);
    settings.memory_mib = 1023u;
    guest_launch_refuse_expect(test, &settings, 7u);
    settings.memory_mib = 16384u;
    guest_launch_refuse_expect_ok(test, &settings);
    settings.memory_mib = 16385u;
    guest_launch_refuse_expect(test, &settings, 7u);
}

static void t_guest_launch_cpu_limits_pinned(ctest_t *test) {
    guest_launch_settings settings = guest_launch_refuse_valid();
    settings.cpu_count = 1u;
    guest_launch_refuse_expect_ok(test, &settings);
    settings.cpu_count = 0u;
    guest_launch_refuse_expect(test, &settings, 8u);
    settings.cpu_count = 8u;
    guest_launch_refuse_expect_ok(test, &settings);
    settings.cpu_count = 9u;
    guest_launch_refuse_expect(test, &settings, 8u);
}

static void t_guest_launch_guest_name_limits_pinned(ctest_t *test) {
    static const char *const refused[] = {"", "Kiosk-Guest", "kiosk_guest", "kiosk/guest", "kiosk,guest", "kiosk guest"};
    char name[40];
    guest_launch_refuse_fill_char(name, 32u, 'a');
    guest_launch_refuse_text(test, GUEST_LAUNCH_NAME, name, 0u);
    guest_launch_refuse_fill_char(name, 33u, 'a');
    guest_launch_refuse_text(test, GUEST_LAUNCH_NAME, name, 9u);
    for (uint32_t index = 0u; index < sizeof refused / sizeof refused[0]; index++) {
        guest_launch_refuse_text(test, GUEST_LAUNCH_NAME, refused[index], 9u);
    }
}

typedef struct guest_launch_refuse_pair {
    const char *path;
    const char *shared;
    uint32_t expected;
} guest_launch_refuse_pair;

static void guest_launch_refuse_judge(ctest_t *test, uint32_t field, const guest_launch_refuse_pair *pair) {
    guest_launch_settings settings = guest_launch_refuse_valid();
    settings.texts[field] = pair->path;
    settings.texts[GUEST_LAUNCH_SHARED_FOLDER] = pair->shared;
    if (pair->expected == 0u) guest_launch_refuse_expect_ok(test, &settings);
    else guest_launch_refuse_expect(test, &settings, pair->expected);
}

static void guest_launch_refuse_all_pairs(ctest_t *test, uint32_t field) {
    static const guest_launch_refuse_pair pairs[] = {
        {"/pictures/x", "/pictures", 14u},
        {"/pictures/deep/x", "/pictures/", 14u},
        {"/pictures", "/pictures", 14u},
        {"//pictures/.//x", "/./pictures/.", 14u},
        {"/pictures-2/x", "/pictures", 0u},
        {"/x", "/x/pictures", 0u},
    };
    for (uint32_t index = 0u; index < sizeof pairs / sizeof pairs[0]; index++) {
        guest_launch_refuse_judge(test, field, &pairs[index]);
    }
}

static void t_guest_launch_shared_folder_shows_nothing_private(ctest_t *test) {
    static const uint32_t fields[] = {GUEST_LAUNCH_PROFILE, GUEST_LAUNCH_PROFILE_KEY, GUEST_LAUNCH_FILTER_SOCKET,
                                      GUEST_LAUNCH_RUN_FOLDER, GUEST_LAUNCH_READER_SOCKET, GUEST_LAUNCH_MONITOR_SOCKET,
                                      GUEST_LAUNCH_CONSOLE_SOCKET};
    static const guest_launch_refuse_pair root = {"/fixture/run", "/", 14u};
    static const guest_launch_refuse_pair run_folder = {"/fixture/run", "/fixture/run", 14u};
    for (uint32_t index = 0u; index < sizeof fields / sizeof fields[0]; index++) {
        guest_launch_refuse_all_pairs(test, fields[index]);
    }
    guest_launch_refuse_judge(test, GUEST_LAUNCH_RUN_FOLDER, &root);
    guest_launch_refuse_judge(test, GUEST_LAUNCH_RUN_FOLDER, &run_folder);
}

static void t_guest_launch_config_shows_nothing_private(ctest_t *test) {
    guest_launch_refuse_text_in_all(test, GUEST_LAUNCH_PROFILE, "/fixture/run/config/x", 14u);
    guest_launch_refuse_text_in_all(test, GUEST_LAUNCH_PROFILE_KEY, "/fixture/run/config/x", 14u);
    guest_launch_refuse_text_in_all(test, GUEST_LAUNCH_PROFILE_KEY, "/fixture//run/./config/deep/x", 14u);
    guest_launch_refuse_text_in_all(test, GUEST_LAUNCH_MONITOR_SOCKET, "/fixture/run/config/x", 14u);
    guest_launch_refuse_text_in_all(test, GUEST_LAUNCH_PROFILE_KEY, "/fixture/run/config.key", 0u);
    guest_launch_refuse_text_in_all(test, GUEST_LAUNCH_PROFILE_KEY, "/fixture/run/key", 0u);
}

static void t_guest_launch_paths_are_all_different(ctest_t *test) {
    static const char *const taken[] = {
        "/fixture/filter/socket/filter.sock", "/fixture/profile.qcow2", "/fixture/profile.key", "/fixture/run/read.sock",
        "/fixture/run", "/fixture/run/stop.sock", "/fixture/run/console.log", "/fixture/run/qemu.pid", "/fixture/run//./stop.sock",
    };
    for (uint32_t index = 0u; index < sizeof taken / sizeof taken[0]; index++) {
        guest_launch_refuse_text_in_all(test, GUEST_LAUNCH_MONITOR_SOCKET, taken[index], 15u);
        guest_launch_refuse_text_in_all(test, GUEST_LAUNCH_CONSOLE_SOCKET, taken[index], 15u);
    }
    guest_launch_refuse_text_in_all(test, GUEST_LAUNCH_READER_SOCKET, "/fixture/run/qmp.sock", 15u);
    guest_launch_refuse_text_in_all(test, GUEST_LAUNCH_FILTER_SOCKET, "/fixture/run/stop.sock", 15u);
    guest_launch_refuse_text_in_all(test, GUEST_LAUNCH_PROFILE_KEY, "/fixture/profile.qcow2", 15u);
    guest_launch_refuse_text_in_all(test, GUEST_LAUNCH_MONITOR_SOCKET, "/fixture/run/stop.sock2", 0u);
}

CTEST_SUITE("guest_launch_refuse",
    {"guest_launch_path_sizes_pinned", t_guest_launch_path_sizes_pinned},
    {"guest_launch_paths_refuse_bad_form", t_guest_launch_paths_refuse_bad_form},
    {"guest_launch_missing_texts_refused", t_guest_launch_missing_texts_refused},
    {"guest_launch_filter_path_is_plain", t_guest_launch_filter_path_is_plain},
    {"guest_launch_paths_allow_dotdot_lookalikes", t_guest_launch_paths_allow_dotdot_lookalikes},
    {"guest_launch_shared_folder_shows_nothing_private", t_guest_launch_shared_folder_shows_nothing_private},
    {"guest_launch_config_shows_nothing_private", t_guest_launch_config_shows_nothing_private},
    {"guest_launch_paths_are_all_different", t_guest_launch_paths_are_all_different},
    {"guest_launch_memory_limits_pinned", t_guest_launch_memory_limits_pinned},
    {"guest_launch_cpu_limits_pinned", t_guest_launch_cpu_limits_pinned},
    {"guest_launch_guest_name_limits_pinned", t_guest_launch_guest_name_limits_pinned})
