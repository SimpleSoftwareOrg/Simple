#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/guest/guest_launch/guest_launch.h"

static guest_launch_settings guest_launch_refuse_valid(void) {
    guest_launch_settings settings;
    settings.image_path = "/fixture/guest/disk.img";
    settings.memory_mib = 2048u;
    settings.cpu_count = 2u;
    settings.monitor_socket_path = "/fixture/run/monitor.sock";
    settings.console_socket_path = "/fixture/run/console.sock";
    settings.shared_folder_path = "/fixture/media";
    settings.guest_name = "kiosk-guest";
    settings.tap_name = "tap-guest-1";
    return settings;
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
    CHECK_EQ_U64(test, count, 26u);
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

static void guest_launch_refuse_set_path(guest_launch_settings *settings, uint32_t field,
                                         const char *path) {
    if (field == 0u) settings->image_path = path;
    else if (field == 1u) settings->monitor_socket_path = path;
    else if (field == 2u) settings->console_socket_path = path;
    else settings->shared_folder_path = path;
}

static void guest_launch_refuse_bad_path(ctest_t *test, const char *path, uint32_t expected) {
    uint32_t field;
    for (field = 0u; field < 4u; field++) {
        guest_launch_settings settings = guest_launch_refuse_valid();
        guest_launch_refuse_set_path(&settings, field, path);
        guest_launch_refuse_expect(test, &settings, expected);
    }
}

static void t_guest_launch_path_sizes_pinned(ctest_t *test) {
    char path[300];
    uint32_t field;
    guest_launch_refuse_fill_path(path, 256u);
    for (field = 0u; field < 4u; field++) {
        guest_launch_settings settings = guest_launch_refuse_valid();
        guest_launch_refuse_set_path(&settings, field, path);
        guest_launch_refuse_expect_ok(test, &settings);
    }
    guest_launch_refuse_fill_path(path, 257u);
    for (field = 0u; field < 4u; field++) {
        guest_launch_settings settings = guest_launch_refuse_valid();
        guest_launch_refuse_set_path(&settings, field, path);
        guest_launch_refuse_expect(test, &settings, 3u);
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

static void t_guest_launch_paths_allow_dotdot_lookalikes(ctest_t *test) {
    guest_launch_settings settings = guest_launch_refuse_valid();
    settings.image_path = "/fixture/a..b/.../file";
    guest_launch_refuse_expect_ok(test, &settings);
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
    guest_launch_settings settings = guest_launch_refuse_valid();
    char name[40];
    guest_launch_refuse_fill_char(name, 32u, 'a');
    settings.guest_name = name;
    guest_launch_refuse_expect_ok(test, &settings);
    guest_launch_refuse_fill_char(name, 33u, 'a');
    guest_launch_refuse_expect(test, &settings, 9u);
    settings.guest_name = "";
    guest_launch_refuse_expect(test, &settings, 9u);
    settings.guest_name = "Kiosk-Guest";
    guest_launch_refuse_expect(test, &settings, 9u);
    settings.guest_name = "kiosk_guest";
    guest_launch_refuse_expect(test, &settings, 9u);
    settings.guest_name = "kiosk/guest";
    guest_launch_refuse_expect(test, &settings, 9u);
}

static void t_guest_launch_tap_name_limits_pinned(ctest_t *test) {
    guest_launch_settings settings = guest_launch_refuse_valid();
    char name[24];
    guest_launch_refuse_fill_char(name, 15u, 'a');
    settings.tap_name = name;
    guest_launch_refuse_expect_ok(test, &settings);
    guest_launch_refuse_fill_char(name, 16u, 'a');
    guest_launch_refuse_expect(test, &settings, 10u);
    settings.tap_name = "";
    guest_launch_refuse_expect(test, &settings, 10u);
    settings.tap_name = "Tap-Guest";
    guest_launch_refuse_expect(test, &settings, 10u);
    settings.tap_name = "tap_guest";
    guest_launch_refuse_expect(test, &settings, 10u);
    settings.tap_name = "tap.guest";
    guest_launch_refuse_expect(test, &settings, 10u);
}

CTEST_SUITE("guest_launch_refuse",
    {"guest_launch_path_sizes_pinned", t_guest_launch_path_sizes_pinned},
    {"guest_launch_paths_refuse_bad_form", t_guest_launch_paths_refuse_bad_form},
    {"guest_launch_paths_allow_dotdot_lookalikes", t_guest_launch_paths_allow_dotdot_lookalikes},
    {"guest_launch_memory_limits_pinned", t_guest_launch_memory_limits_pinned},
    {"guest_launch_cpu_limits_pinned", t_guest_launch_cpu_limits_pinned},
    {"guest_launch_guest_name_limits_pinned", t_guest_launch_guest_name_limits_pinned},
    {"guest_launch_tap_name_limits_pinned", t_guest_launch_tap_name_limits_pinned})
