#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/desk/guest_cfg/guest_cfg.h"
#include "ctest/ctest.h"

typedef struct guest_cfg_line {
    const char *key;
    const char *value;
} guest_cfg_line;

static const guest_cfg_line guest_cfg_lines[] = {
    {"guest_name", "kiosk-guest"},
    {"guest_kernel_path", "/fixture/image/vmlinuz"},
    {"guest_initrd_path", "/fixture/image/initrd.img"},
    {"guest_image_path", "/fixture/image/system.qcow2"},
    {"guest_profile_path", "/fixture/profile.qcow2"},
    {"guest_profile_key_path", "/fixture/profile.key"},
    {"guest_filter_socket_path", "/fixture/filter/socket/filter.sock"},
    {"guest_run_folder_path", "/fixture/run"},
    {"guest_shared_folder_path", "/fixture/run/media"},
    {"guest_reader_socket_path", "/fixture/run/read.sock"},
    {"guest_monitor_socket_path", "/fixture/run/qmp.sock"},
    {"guest_console_socket_path", "/fixture/run/vnc.sock"},
    {"guest_memory_mib", "3072"},
    {"guest_cpu_count", "4"},
};

enum { GUEST_CFG_LINE_COUNT = sizeof guest_cfg_lines / sizeof guest_cfg_lines[0] };

static guest_cfg guest_cfg_read;
static const guest_cfg_defaults guest_cfg_no_defaults;

static const char *guest_cfg_test_take(const char *key, const char *value) {
    return guest_cfg_take(&guest_cfg_read, core_str_from_cstr(key), core_str_from_cstr(value));
}

static void guest_cfg_test_fill(ctest_t *test, uint32_t left_out) {
    memset(&guest_cfg_read, 0, sizeof guest_cfg_read);
    for (uint32_t index = 0u; index < GUEST_CFG_LINE_COUNT; index++) {
        if (index == left_out) continue;
        CHECK(test, guest_cfg_test_take(guest_cfg_lines[index].key, guest_cfg_lines[index].value) == NULL);
    }
}

static void guest_cfg_test_refuse(ctest_t *test, const char *key, const char *value, const char *expected) {
    static guest_cfg empty;
    const char *reason;
    memset(&guest_cfg_read, 0, sizeof guest_cfg_read);
    reason = guest_cfg_test_take(key, value);
    CHECK(test, reason != NULL);
    if (reason != NULL) CHECK_EQ_STR(test, reason, expected);
    CHECK_EQ_MEM(test, &guest_cfg_read, sizeof guest_cfg_read, &empty, sizeof empty);
}

static void t_guest_cfg_all_settings_reach_the_launch(ctest_t *test) {
    guest_launch_settings launch;
    guest_cfg_problem problem = {"", ""};
    CHECK_EQ_U64(test, GUEST_CFG_LINE_COUNT, GUEST_CFG_FIELD_COUNT);
    guest_cfg_test_fill(test, GUEST_CFG_LINE_COUNT);
    CHECK(test, guest_cfg_resolve(&guest_cfg_read, &guest_cfg_no_defaults, &launch, &problem));
    for (uint32_t field = 0u; field < GUEST_LAUNCH_TEXT_COUNT; field++) {
        CHECK_EQ_STR(test, launch.texts[field], guest_cfg_lines[field].value);
    }
    CHECK_EQ_U64(test, launch.memory_mib, 3072u);
    CHECK_EQ_U64(test, launch.cpu_count, 4u);
}

static void t_guest_cfg_each_missing_setting_is_named(ctest_t *test) {
    for (uint32_t index = 0u; index < GUEST_CFG_LINE_COUNT; index++) {
        guest_launch_settings launch;
        guest_cfg_problem problem = {"", ""};
        bool resolved;
        guest_cfg_test_fill(test, index);
        resolved = guest_cfg_resolve(&guest_cfg_read, &guest_cfg_no_defaults, &launch, &problem);
        CHECK(test, resolved == (index == GUEST_LAUNCH_INITRD));
        if (resolved) {
            CHECK(test, launch.texts[GUEST_LAUNCH_INITRD] == NULL);
            continue;
        }
        CHECK_EQ_STR(test, problem.key, guest_cfg_lines[index].key);
        CHECK_EQ_STR(test, problem.reason, "missing");
    }
}

static void t_guest_cfg_defaults_fill_only_gaps(ctest_t *test) {
    guest_cfg_defaults defaults = {"/fixture/other.sock", "/fixture/other"};
    guest_launch_settings launch;
    guest_cfg_problem problem = {"", ""};
    guest_cfg_test_fill(test, GUEST_LAUNCH_MONITOR_SOCKET);
    CHECK(test, guest_cfg_resolve(&guest_cfg_read, &defaults, &launch, &problem));
    CHECK_EQ_STR(test, launch.texts[GUEST_LAUNCH_MONITOR_SOCKET], "/fixture/other.sock");
    CHECK_EQ_STR(test, launch.texts[GUEST_LAUNCH_SHARED_FOLDER], "/fixture/run/media");
    guest_cfg_test_fill(test, GUEST_LAUNCH_SHARED_FOLDER);
    CHECK(test, guest_cfg_resolve(&guest_cfg_read, &defaults, &launch, &problem));
    CHECK_EQ_STR(test, launch.texts[GUEST_LAUNCH_MONITOR_SOCKET], "/fixture/run/qmp.sock");
    CHECK_EQ_STR(test, launch.texts[GUEST_LAUNCH_SHARED_FOLDER], "/fixture/other");
}

static void t_guest_cfg_twice_refused(ctest_t *test) {
    guest_cfg_test_fill(test, GUEST_CFG_LINE_COUNT);
    for (uint32_t index = 0u; index < GUEST_CFG_LINE_COUNT; index++) {
        const char *reason = guest_cfg_test_take(guest_cfg_lines[index].key, guest_cfg_lines[index].value);
        CHECK(test, reason != NULL);
        if (reason != NULL) CHECK_EQ_STR(test, reason, "duplicate");
    }
}

static void t_guest_cfg_bad_values_say_why(ctest_t *test) {
    guest_cfg_test_refuse(test, "guest_kernel_path", "vmlinuz", "path_not_absolute");
    guest_cfg_test_refuse(test, "guest_initrd_path", "/fixture/../initrd.img", "path_dotdot");
    guest_cfg_test_refuse(test, "guest_profile_path", "/fixture/a,b", "path_comma");
    guest_cfg_test_refuse(test, "guest_profile_key_path", "/fixture/a\tb", "path_control_byte");
    guest_cfg_test_refuse(test, "guest_filter_socket_path", "/fixture/a b", "path_not_plain");
    guest_cfg_test_refuse(test, "guest_name", "Kiosk", "guest_name_invalid");
    guest_cfg_test_refuse(test, "guest_memory_mib", "1023", "memory_out_of_range");
    guest_cfg_test_refuse(test, "guest_cpu_count", "9", "cpu_out_of_range");
    guest_cfg_test_refuse(test, "guest_cpu_count", "4294967298", "not_a_number");
    guest_cfg_test_refuse(test, "guest_memory_mib", "-1", "not_a_number");
    guest_cfg_test_refuse(test, "guest_memory_mib", "", "not_a_number");
    guest_cfg_test_refuse(test, "guest_other", "/fixture", "unknown_setting");
}

static void t_guest_cfg_long_values_refused(ctest_t *test) {
    char path[300];
    memset(path, 'a', sizeof path);
    path[0] = '/';
    path[257] = '\0';
    guest_cfg_test_refuse(test, "guest_image_path", path, "path_too_long");
    path[108] = '\0';
    guest_cfg_test_refuse(test, "guest_reader_socket_path", path, "path_too_long");
    path[98] = '\0';
    guest_cfg_test_refuse(test, "guest_run_folder_path", path, "path_too_long");
}

static void t_guest_cfg_nul_in_value_refused(ctest_t *test) {
    static const char value[] = "/fixture\0/image";
    const char *reason;
    memset(&guest_cfg_read, 0, sizeof guest_cfg_read);
    reason = guest_cfg_take(&guest_cfg_read, core_str_from_cstr("guest_image_path"),
                            (core_str_t){value, sizeof value - 1u});
    CHECK(test, reason != NULL);
    if (reason != NULL) CHECK_EQ_STR(test, reason, "path_control_byte");
}

static void t_guest_cfg_tap_name_says_what_replaced_it(ctest_t *test) {
    CHECK(test, guest_cfg_key_known(core_str_from_cstr("guest_tap_name")));
    guest_cfg_test_refuse(test, "guest_tap_name", "tap-guest-1", "replaced_by_guest_filter_socket_path");
}

static void t_guest_cfg_keys_are_known_exactly(ctest_t *test) {
    for (uint32_t index = 0u; index < GUEST_CFG_LINE_COUNT; index++) {
        CHECK(test, guest_cfg_key_known(core_str_from_cstr(guest_cfg_lines[index].key)));
    }
    CHECK(test, !guest_cfg_key_known(core_str_from_cstr("guest_media_dir")));
    CHECK(test, !guest_cfg_key_known(core_str_from_cstr("guest_proxy_path")));
    CHECK(test, !guest_cfg_key_known(core_str_from_cstr("")));
}

static void t_guest_cfg_explain_names_the_setting(ctest_t *test) {
    guest_launch_settings launch;
    guest_cfg_problem problem = {"", ""};
    guest_cfg_test_fill(test, GUEST_CFG_LINE_COUNT);
    CHECK(test, guest_cfg_resolve(&guest_cfg_read, &guest_cfg_no_defaults, &launch, &problem));
    launch.texts[GUEST_LAUNCH_SHARED_FOLDER] = "media";
    guest_cfg_explain(&launch, GUEST_LAUNCH_PATH_ABSOLUTE, &problem);
    CHECK_EQ_STR(test, problem.key, "guest_shared_folder_path");
    CHECK_EQ_STR(test, problem.reason, "path_not_absolute");
    launch.texts[GUEST_LAUNCH_SHARED_FOLDER] = "/fixture/run/media";
    guest_cfg_explain(&launch, GUEST_LAUNCH_BUFFER_TOO_SMALL, &problem);
    CHECK_EQ_STR(test, problem.key, "guest_args");
    CHECK_EQ_STR(test, problem.reason, "buffer_too_small");
    guest_cfg_explain(&launch, GUEST_LAUNCH_PATH_SHOWN, &problem);
    CHECK_EQ_STR(test, problem.key, "guest_args");
    CHECK_EQ_STR(test, problem.reason, "private_path_in_a_folder_of_the_guest");
    guest_cfg_explain(&launch, GUEST_LAUNCH_PATH_TWICE, &problem);
    CHECK_EQ_STR(test, problem.reason, "path_used_twice");
    guest_cfg_explain(&launch, 99u, &problem);
    CHECK_EQ_STR(test, problem.reason, "invalid");
}

CTEST_SUITE("guest_cfg",
    {"guest_cfg_all_settings_reach_the_launch", t_guest_cfg_all_settings_reach_the_launch},
    {"guest_cfg_each_missing_setting_is_named", t_guest_cfg_each_missing_setting_is_named},
    {"guest_cfg_defaults_fill_only_gaps", t_guest_cfg_defaults_fill_only_gaps},
    {"guest_cfg_twice_refused", t_guest_cfg_twice_refused},
    {"guest_cfg_bad_values_say_why", t_guest_cfg_bad_values_say_why},
    {"guest_cfg_long_values_refused", t_guest_cfg_long_values_refused},
    {"guest_cfg_nul_in_value_refused", t_guest_cfg_nul_in_value_refused},
    {"guest_cfg_tap_name_says_what_replaced_it", t_guest_cfg_tap_name_says_what_replaced_it},
    {"guest_cfg_keys_are_known_exactly", t_guest_cfg_keys_are_known_exactly},
    {"guest_cfg_explain_names_the_setting", t_guest_cfg_explain_names_the_setting})
