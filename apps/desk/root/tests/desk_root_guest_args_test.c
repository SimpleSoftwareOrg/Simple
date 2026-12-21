#include <string.h>

#include "apps/desk/root/tests/desk_root_kit.h"
#include "ctest/ctest.h"
#include "systems/desk/guest/guest_gate/guest_gate.h"

static desk_root_kit guest_args_kit;
static desk_root_settings guest_args_parsed;
static char guest_args_why_buf[128];
static desk_root_guest_args_io guest_args_io;
static char guest_args_output[8192];
static size_t guest_args_output_len;

static const char desk_guest_args_test_valid_settings[] =
    "guest_image_path /fixture/guest/disk.img\n"
    "guest_memory_mib 2048\n"
    "guest_cpu_count 2\n"
    "guest_monitor_socket_path /fixture/run/monitor.sock\n"
    "guest_console_socket_path /fixture/run/console.sock\n"
    "guest_tap_name tap-guest-1\n"
    "guest_shared_folder_path /fixture/media\n"
    "guest_name kiosk-guest\n";

static const char desk_guest_args_test_default_settings[] =
    "guest_image_path /fixture/guest/disk.img\n"
    "guest_memory_mib 2048\n"
    "guest_cpu_count 2\n"
    "guest_console_socket_path /fixture/run/console.sock\n"
    "guest_tap_name tap-guest-1\n"
    "guest_name kiosk-guest\n"
    "guest_media_dir /fixture/staged-media\n";

static const char desk_guest_args_test_expected_output[] =
    "qemu-system-x86_64\n"
    "-name\n"
    "guest=kiosk-guest\n"
    "-enable-kvm\n"
    "-nodefaults\n"
    "-m\n"
    "2048\n"
    "-smp\n"
    "2\n"
    "-drive\n"
    "file=/fixture/guest/disk.img,if=virtio,media=disk\n"
    "-device\n"
    "virtio-vga,edid=on,xres=1280,yres=800\n"
    "-device\n"
    "virtio-keyboard-pci\n"
    "-device\n"
    "virtio-tablet-pci\n"
    "-qmp\n"
    "unix:/fixture/run/monitor.sock,server=on,wait=off\n"
    "-vnc\n"
    "unix:/fixture/run/console.sock\n"
    "-netdev\n"
    "tap,id=guestnet0,ifname=tap-guest-1,script=no,downscript=no\n"
    "-device\n"
    "virtio-net-pci,netdev=guestnet0\n"
    "-virtfs\n"
    "local,path=/fixture/media,mount_tag=media,security_model=none,readonly=on\n";

static void desk_guest_args_test_say(void *context, bool error, core_str_t line) {
    (void)context;
    (void)error;
    if (line.len + 1u > sizeof guest_args_output - guest_args_output_len) return;
    memcpy(guest_args_output + guest_args_output_len, line.ptr, line.len);
    guest_args_output_len += line.len;
    guest_args_output[guest_args_output_len] = '\n';
    guest_args_output_len += 1u;
}

static void desk_guest_args_test_set_stat(desk_root_kit *kit, desk_ctl_stat_rc kind,
                                          uint32_t owner, uint32_t mode) {
    desk_kit_stat_entry *slot;
    memset(kit->stat_rows, 0, sizeof kit->stat_rows);
    slot = &kit->stat_rows[0];
    slot->used = 1u;
    slot->result = kind;
    slot->info.owner_uid = owner;
    slot->info.mode = mode;
    memcpy(slot->path, "/etc/desk/desk.cfg", 19u);
}

static bool desk_guest_args_test_prepare(const char *settings_text) {
    ports_kfs_t files;
    desk_kit_reset(&guest_args_kit, 1800000000);
    guest_args_output_len = 0u;
    memset(guest_args_output, 0, sizeof guest_args_output);
    guest_args_kit.settings.settings_full = core_str_from_cstr("/etc/desk/desk.cfg");
    guest_args_kit.settings.settings_dir = core_str_from_cstr("/etc/desk");
    guest_args_kit.settings.settings_file = core_str_from_cstr("desk.cfg");
    guest_args_kit.settings.owner_uid = DESK_KIT_LOCK_UID;
    guest_args_kit.settings.has_owner_uid = 1u;
    guest_args_kit.world.say = desk_guest_args_test_say;
    desk_guest_args_test_set_stat(&guest_args_kit, DESK_CTL_STAT_REGULAR, DESK_KIT_LOCK_UID, 0600u);
    files = simfs_port(&guest_args_kit.settings_fs);
    return files.ops->replace(files.ctx, core_str_from_cstr("desk.cfg"), settings_text,
                              strlen(settings_text), 0600u) == PORTS_KFS_OK;
}

static int32_t desk_guest_args_test_run(void) {
    return desk_root_cmd_guest_args(&guest_args_kit.world, &guest_args_kit.settings, &guest_args_io);
}

static void desk_guest_args_test_expect_bad(ctest_t *test, const char *settings_text,
                                            const char *expected_line) {
    bool ready = desk_guest_args_test_prepare(settings_text);
    CHECK(test, ready);
    if (!ready) return;
    CHECK_EQ_I64(test, desk_guest_args_test_run(), 1);
    CHECK_EQ_U64(test, guest_args_output_len, strlen(expected_line));
    CHECK_EQ_MEM(test, guest_args_output, guest_args_output_len, expected_line, strlen(expected_line));
    CHECK_EQ_U64(test, guest_args_kit.open_place_mask, 32u);
    CHECK_EQ_U64(test, guest_args_kit.open_place_calls, 1u);
}

static void desk_guest_args_test_expect_file_refusal(ctest_t *test, const char *expected_line) {
    CHECK_EQ_I64(test, desk_guest_args_test_run(), 1);
    CHECK_EQ_U64(test, guest_args_output_len, strlen(expected_line));
    CHECK_EQ_MEM(test, guest_args_output, guest_args_output_len, expected_line, strlen(expected_line));
    CHECK_EQ_U64(test, guest_args_kit.open_place_mask, 0u);
    CHECK_EQ_U64(test, guest_args_kit.open_place_calls, 0u);
}

static void t_guest_args_full_output_matches_bytes(ctest_t *test) {
    bool ready = desk_guest_args_test_prepare(desk_guest_args_test_valid_settings);
    CHECK(test, ready);
    if (!ready) return;
    guest_args_kit.only_place = DESK_ROOT_PLACE_SETTINGS;
    CHECK_EQ_I64(test, desk_guest_args_test_run(), 0);
    CHECK_EQ_U64(test, guest_args_output_len, sizeof desk_guest_args_test_expected_output - 1u);
    CHECK_EQ_MEM(test, guest_args_output, guest_args_output_len,
                 desk_guest_args_test_expected_output, sizeof desk_guest_args_test_expected_output - 1u);
    CHECK_EQ_U64(test, guest_args_kit.open_place_calls, 1u);
    CHECK_EQ_U64(test, guest_args_kit.open_place_mask, 32u);
}

static void t_guest_args_opens_only_settings_file(ctest_t *test) {
    bool ready = desk_guest_args_test_prepare(desk_guest_args_test_valid_settings);
    CHECK(test, ready);
    if (!ready) return;
    guest_args_kit.only_place = DESK_ROOT_PLACE_SETTINGS;
    guest_args_kit.open_place_mask = 0u;
    guest_args_kit.open_place_calls = 0u;
    CHECK_EQ_I64(test, desk_guest_args_test_run(), 0);
    CHECK_EQ_U64(test, guest_args_kit.open_place_calls, 1u);
    CHECK_EQ_U64(test, guest_args_kit.open_place_mask, 32u);
}

static void t_guest_args_parse_flags(ctest_t *test) {
    char *argv[] = {
        "desk_worker", "guest-args", "--settings", "/etc/desk/desk.cfg",
        "--program", "/fixture/bin/emulator", "--socket", "/fixture/run/qmp.sock",
    };
    core_buf_t why;
    (void)core_buf_init(&why, guest_args_why_buf, sizeof guest_args_why_buf);
    CHECK(test, desk_root_parse_args(8, argv, &guest_args_parsed, &why));
    CHECK_EQ_U64(test, guest_args_parsed.mode, 7u);
    CHECK_EQ_MEM(test, guest_args_parsed.settings_dir.ptr, guest_args_parsed.settings_dir.len, "/etc/desk", 9u);
    CHECK_EQ_MEM(test, guest_args_parsed.settings_file.ptr, guest_args_parsed.settings_file.len, "desk.cfg", 8u);
    CHECK_EQ_MEM(test, guest_args_parsed.guest_program.ptr, guest_args_parsed.guest_program.len,
                 "/fixture/bin/emulator", 21u);
    CHECK_EQ_MEM(test, guest_args_parsed.socket_path.ptr, guest_args_parsed.socket_path.len,
                 "/fixture/run/qmp.sock", 21u);
}

static void t_guest_args_parse_requires_settings(ctest_t *test) {
    char *argv[] = {"desk_worker", "guest-args", "--program", "/fixture/bin/emulator"};
    core_buf_t why;
    (void)core_buf_init(&why, guest_args_why_buf, sizeof guest_args_why_buf);
    CHECK(test, !desk_root_parse_args(4, argv, &guest_args_parsed, &why));
}

static void t_guest_args_program_override_printed(ctest_t *test) {
    bool ready = desk_guest_args_test_prepare(desk_guest_args_test_valid_settings);
    CHECK(test, ready);
    if (!ready) return;
    guest_args_kit.settings.guest_program = core_str_from_cstr("/fixture/bin/emulator");
    CHECK_EQ_I64(test, desk_guest_args_test_run(), 0);
    CHECK_EQ_MEM(test, guest_args_output, 22u, "/fixture/bin/emulator\n", 22u);
    CHECK(test, desk_kit_has_bytes(guest_args_output, guest_args_output_len, "\n-name\n"));
}

static void t_guest_args_monitor_and_shared_defaults(ctest_t *test) {
    bool ready = desk_guest_args_test_prepare(desk_guest_args_test_default_settings);
    CHECK(test, ready);
    if (!ready) return;
    guest_args_kit.settings.socket_path = core_str_from_cstr("/fixture/run/qmp-default.sock");
    CHECK_EQ_I64(test, desk_guest_args_test_run(), 0);
    CHECK(test, desk_kit_has_bytes(guest_args_output, guest_args_output_len,
                                   "unix:/fixture/run/qmp-default.sock,server=on,wait=off\n"));
    CHECK(test, desk_kit_has_bytes(guest_args_output, guest_args_output_len,
                                   "local,path=/fixture/staged-media,mount_tag=media,security_model=none,readonly=on\n"));
}

static void t_guest_args_shared_defaults_to_root_media_dir(ctest_t *test) {
    static const char settings_text[] =
        "guest_image_path /fixture/guest/disk.img\n"
        "guest_memory_mib 2048\n"
        "guest_cpu_count 2\n"
        "guest_monitor_socket_path /fixture/run/monitor.sock\n"
        "guest_console_socket_path /fixture/run/console.sock\n"
        "guest_tap_name tap-guest-1\n"
        "guest_name kiosk-guest\n";
    bool ready = desk_guest_args_test_prepare(settings_text);
    CHECK(test, ready);
    if (!ready) return;
    guest_args_kit.settings.guest_media_dir = core_str_from_cstr("/fixture/root-media");
    CHECK_EQ_I64(test, desk_guest_args_test_run(), 0);
    CHECK(test, desk_kit_has_bytes(guest_args_output, guest_args_output_len,
                                   "local,path=/fixture/root-media,mount_tag=media,security_model=none,readonly=on\n"));
}

static void t_guest_args_missing_monitor_socket_refused(ctest_t *test) {
    static const char expected_line[] = "desk_worker: guest_monitor_socket_path: missing\n";
    bool ready = desk_guest_args_test_prepare(desk_guest_args_test_default_settings);
    CHECK(test, ready);
    if (!ready) return;
    guest_args_kit.settings.socket_path = core_str_from_cstr("");
    CHECK_EQ_I64(test, desk_guest_args_test_run(), 1);
    CHECK_EQ_U64(test, guest_args_output_len, sizeof expected_line - 1u);
    CHECK_EQ_MEM(test, guest_args_output, guest_args_output_len,
                 expected_line, sizeof expected_line - 1u);
}

static void t_guest_args_bad_image_path(ctest_t *test) {
    desk_guest_args_test_expect_bad(test, "guest_image_path fixture/guest/disk.img\n",
                                    "desk_worker: guest_image_path: path_not_absolute\n");
}

static void t_guest_args_bad_memory(ctest_t *test) {
    desk_guest_args_test_expect_bad(test, "guest_memory_mib 512\n",
                                    "desk_worker: guest_memory_mib: memory_out_of_range\n");
}

static void t_guest_args_bad_cpu_count(ctest_t *test) {
    desk_guest_args_test_expect_bad(test, "guest_cpu_count 9\n",
                                    "desk_worker: guest_cpu_count: cpu_out_of_range\n");
}

static void t_guest_args_bad_monitor_path(ctest_t *test) {
    desk_guest_args_test_expect_bad(test, "guest_monitor_socket_path /fixture/../monitor.sock\n",
                                    "desk_worker: guest_monitor_socket_path: path_dotdot\n");
}

static void t_guest_args_bad_console_path(ctest_t *test) {
    desk_guest_args_test_expect_bad(test, "guest_console_socket_path /fixture/bad,console.sock\n",
                                    "desk_worker: guest_console_socket_path: path_comma\n");
}

static void t_guest_args_bad_tap_name(ctest_t *test) {
    desk_guest_args_test_expect_bad(test, "guest_tap_name Bad_Tap\n",
                                    "desk_worker: guest_tap_name: tap_name_invalid\n");
}

static void t_guest_args_bad_shared_folder(ctest_t *test) {
    desk_guest_args_test_expect_bad(test, "guest_shared_folder_path relative/media\n",
                                    "desk_worker: guest_shared_folder_path: path_not_absolute\n");
}

static void t_guest_args_bad_guest_name(ctest_t *test) {
    desk_guest_args_test_expect_bad(test, "guest_name Bad_Guest\n",
                                    "desk_worker: guest_name: guest_name_invalid\n");
}

static void t_guest_args_unknown_key_still_unknown_setting(ctest_t *test) {
    desk_guest_args_test_expect_bad(test, "guest_unknown_key value\n",
                                    "desk_worker: settings line 1: unknown_setting\n");
}

static void t_guest_args_settings_bad_owner_refused(ctest_t *test) {
    bool ready = desk_guest_args_test_prepare(desk_guest_args_test_valid_settings);
    CHECK(test, ready);
    if (!ready) return;
    desk_guest_args_test_set_stat(&guest_args_kit, DESK_CTL_STAT_REGULAR, 2002u, 0600u);
    desk_guest_args_test_expect_file_refusal(test, "desk_worker: settings_bad_owner\n");
}

static void t_guest_args_settings_bad_mode_refused(ctest_t *test) {
    bool ready = desk_guest_args_test_prepare(desk_guest_args_test_valid_settings);
    CHECK(test, ready);
    if (!ready) return;
    desk_guest_args_test_set_stat(&guest_args_kit, DESK_CTL_STAT_REGULAR, DESK_KIT_LOCK_UID, 0664u);
    desk_guest_args_test_expect_file_refusal(test, "desk_worker: settings_writable_by_others\n");
}

static void t_guest_args_settings_symlink_refused(ctest_t *test) {
    bool ready = desk_guest_args_test_prepare(desk_guest_args_test_valid_settings);
    CHECK(test, ready);
    if (!ready) return;
    desk_guest_args_test_set_stat(&guest_args_kit, DESK_CTL_STAT_SYMLINK, DESK_KIT_LOCK_UID, 0600u);
    desk_guest_args_test_expect_file_refusal(test, "desk_worker: settings_symlink\n");
}

static void t_guest_args_settings_missing_refused(ctest_t *test) {
    bool ready = desk_guest_args_test_prepare(desk_guest_args_test_valid_settings);
    CHECK(test, ready);
    if (!ready) return;
    desk_guest_args_test_set_stat(&guest_args_kit, DESK_CTL_STAT_MISSING, DESK_KIT_LOCK_UID, 0600u);
    desk_guest_args_test_expect_file_refusal(test, "desk_worker: settings_unavailable\n");
}

static void t_guest_args_line_break_value_refused_by_launch(ctest_t *test) {
    guest_launch_settings launch = {
        .image_path = "/fixture/guest/disk.img",
        .memory_mib = 2048u,
        .cpu_count = 2u,
        .monitor_socket_path = "/fixture/run/monitor.sock",
        .console_socket_path = "/fixture/run/console.sock",
        .shared_folder_path = "/fixture/media",
        .guest_name = "kiosk-guest",
        .tap_name = "tap-guest-1",
    };
    char buffer[64];
    uint32_t count = 0u;
    launch.image_path = "/fixture/guest\n/double.img";
    CHECK_EQ_U64(test, guest_gate_launch_arguments(&launch, buffer, sizeof buffer, &count), 4u);
    launch.image_path = "/fixture/guest/disk.img";
    launch.guest_name = "kiosk\nguest";
    CHECK_EQ_U64(test, guest_gate_launch_arguments(&launch, buffer, sizeof buffer, &count), 9u);
    launch.guest_name = "kiosk-guest";
    launch.tap_name = "tap\nguest";
    CHECK_EQ_U64(test, guest_gate_launch_arguments(&launch, buffer, sizeof buffer, &count), 10u);
}

static void t_guest_args_line_break_settings_refused(ctest_t *test) {
    desk_guest_args_test_expect_bad(test, "guest_name kiosk\rguest\n",
                                    "desk_worker: settings line 1: bad_line_chars\n");
}

CTEST_SUITE("desk_root_guest_args",
    {"guest_args_full_output_matches_bytes", t_guest_args_full_output_matches_bytes},
    {"guest_args_opens_only_settings_file", t_guest_args_opens_only_settings_file},
    {"guest_args_parse_flags", t_guest_args_parse_flags},
    {"guest_args_parse_requires_settings", t_guest_args_parse_requires_settings},
    {"guest_args_program_override_printed", t_guest_args_program_override_printed},
    {"guest_args_monitor_and_shared_defaults", t_guest_args_monitor_and_shared_defaults},
    {"guest_args_shared_defaults_to_root_media_dir", t_guest_args_shared_defaults_to_root_media_dir},
    {"guest_args_missing_monitor_socket_refused", t_guest_args_missing_monitor_socket_refused},
    {"guest_args_bad_image_path", t_guest_args_bad_image_path},
    {"guest_args_bad_memory", t_guest_args_bad_memory},
    {"guest_args_bad_cpu_count", t_guest_args_bad_cpu_count},
    {"guest_args_bad_monitor_path", t_guest_args_bad_monitor_path},
    {"guest_args_bad_console_path", t_guest_args_bad_console_path},
    {"guest_args_bad_tap_name", t_guest_args_bad_tap_name},
    {"guest_args_bad_shared_folder", t_guest_args_bad_shared_folder},
    {"guest_args_bad_guest_name", t_guest_args_bad_guest_name},
    {"guest_args_unknown_key_still_unknown_setting", t_guest_args_unknown_key_still_unknown_setting},
    {"guest_args_settings_bad_owner_refused", t_guest_args_settings_bad_owner_refused},
    {"guest_args_settings_bad_mode_refused", t_guest_args_settings_bad_mode_refused},
    {"guest_args_settings_symlink_refused", t_guest_args_settings_symlink_refused},
    {"guest_args_settings_missing_refused", t_guest_args_settings_missing_refused},
    {"guest_args_line_break_value_refused_by_launch", t_guest_args_line_break_value_refused_by_launch},
    {"guest_args_line_break_settings_refused", t_guest_args_line_break_settings_refused})
