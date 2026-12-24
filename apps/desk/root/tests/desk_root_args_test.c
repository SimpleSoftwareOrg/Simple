#include <string.h>

#include "apps/desk/root/tests/desk_root_kit.h"
#include "ctest/ctest.h"

static desk_root_kit args_kit;
static desk_root_settings args_parsed;
static desk_root_settings args_bad;
static char args_why_buf[128];

static void t_desk_root_parse_valid_settings(ctest_t *test) {
    char *argv[] = {
        "desk_worker", "serve",
        "--data", "data",
        "--blobs", "blobs",
        "--shots", "/var/shots",
        "--credentials", "/etc/desk/desk.creds",
        "--socket", "qmp.sock",
        "--lock", "console.lock",
        "--lock-uid", "1001",
        "--club-host", "club.test.example",
    };
    core_buf_t why;
    (void)core_buf_init(&why, args_why_buf, sizeof args_why_buf);
    CHECK(test, desk_root_parse_args(18, argv, &args_parsed, &why));
    CHECK_EQ_MEM(test, args_parsed.creds_dir.ptr, args_parsed.creds_dir.len, "/etc/desk", 9u);
    CHECK_EQ_MEM(test, args_parsed.creds_file.ptr, args_parsed.creds_file.len, "desk.creds", 10u);
    CHECK_EQ_U64(test, args_parsed.lock_uid, 1001u);
    CHECK_EQ_U64(test, args_parsed.display_width, 1280u);
    CHECK_EQ_U64(test, args_parsed.display_height, 800u);
    CHECK_EQ_U64(test, args_parsed.verifier_timeout_s, 5u);
    CHECK_EQ_U64(test, args_parsed.qmp_timeout_ms, 5000u);
}

static void t_desk_root_takes_a_reader_socket_once(ctest_t *test) {
    char *argv[] = {"desk_worker", "serve", "--reader-socket", "run/reader.sock", "--reader-socket", "run/other.sock"};
    core_buf_t why;
    (void)core_buf_init(&why, args_why_buf, sizeof args_why_buf);
    CHECK(test, !desk_root_parse_args(6, argv, &args_bad, &why));
    CHECK_EQ_MEM(test, args_bad.reader_socket.ptr, args_bad.reader_socket.len, "run/reader.sock", 15u);
}

static void t_desk_root_takes_a_guest_folder_once(ctest_t *test) {
    char *argv[] = {"desk_worker", "serve", "--guest-folder", "run/guest", "--guest-folder", "run/other"};
    core_buf_t why;
    (void)core_buf_init(&why, args_why_buf, sizeof args_why_buf);
    CHECK(test, !desk_root_parse_args(6, argv, &args_bad, &why));
    CHECK_EQ_MEM(test, args_bad.guest_folder.ptr, args_bad.guest_folder.len, "run/guest", 9u);
}

static void t_desk_root_refuses_a_guest_folder_with_a_control_byte(ctest_t *test) {
    desk_kit_reset(&args_kit, 1800000000);
    args_bad = args_kit.settings;
    args_bad.guest_folder = core_str_from_cstr("run/\x01other");
    CHECK_EQ_I64(test, desk_root_open_app(&args_kit.world, &args_kit.app, &args_kit.memory, &args_bad), DESK_APP_E_CONFIG);
    CHECK_EQ_U64(test, args_kit.open_place_calls, 0u);
}

static void t_desk_root_refuses_bad_settings_before_open(ctest_t *test) {
    core_buf_t why;
    char *bad_argv[] = {
        "desk_worker", "serve", "--data", "data", "--bogus", "x",
    };
    (void)core_buf_init(&why, args_why_buf, sizeof args_why_buf);
    desk_kit_reset(&args_kit, 1800000000);
    CHECK(test, !desk_root_parse_args(6, bad_argv, &args_bad, &why));
    args_bad = args_kit.settings;
    args_bad.club_host = core_str_from_cstr("https://club.test.example");
    CHECK_EQ_I64(test, desk_root_open_app(&args_kit.world, &args_kit.app, &args_kit.memory, &args_bad),
                 DESK_APP_E_CONFIG);
    CHECK_EQ_U64(test, args_kit.open_place_calls, 0u);
    args_bad = args_kit.settings;
    args_bad.verifier_secret_name = args_bad.club_secret_name;
    CHECK_EQ_I64(test, desk_root_open_app(&args_kit.world, &args_kit.app, &args_kit.memory, &args_bad),
                 DESK_APP_E_CONFIG);
    CHECK_EQ_U64(test, args_kit.open_place_calls, 0u);
    args_bad = args_kit.settings;
    args_bad.shots_dir = core_str_from_cstr("/var/shots/");
    CHECK_EQ_I64(test, desk_root_open_app(&args_kit.world, &args_kit.app, &args_kit.memory, &args_bad),
                 DESK_APP_E_CONFIG);
    CHECK_EQ_U64(test, args_kit.open_place_calls, 0u);
    args_bad = args_kit.settings;
    args_bad.verifier_timeout_s = 0u;
    CHECK_EQ_I64(test, desk_root_open_app(&args_kit.world, &args_kit.app, &args_kit.memory, &args_bad),
                 DESK_APP_E_CONFIG);
    CHECK_EQ_U64(test, args_kit.open_place_calls, 0u);
}

static void t_desk_root_refuses_bad_credentials_file(ctest_t *test) {
    desk_kit_reset(&args_kit, 1800000000);
    CHECK(test, desk_kit_write_creds(&args_kit, "OTHER_TOKEN=fake-value-12345\n"));
    CHECK_EQ_I64(test, desk_root_open_app(&args_kit.world, &args_kit.app, &args_kit.memory, &args_kit.settings),
                 DESK_APP_E_SECRETS);
    CHECK(test, desk_kit_write_creds(&args_kit,
        "DESK_CLUB_TOKEN=fake-club-secret-token-99\n"
        "DESK_CLUB_TOKEN_HOSTS=other.test.example\n"));
    CHECK_EQ_I64(test, desk_root_open_app(&args_kit.world, &args_kit.app, &args_kit.memory, &args_kit.settings),
                 DESK_APP_E_SECRETS);
    CHECK(test, desk_kit_write_creds(&args_kit,
        "DESK_CLUB_TOKEN=fake-club-secret-token-99\n"
        "DESK_CLUB_TOKEN_HOSTS=club.test.example\n"
        "DESK_VERIFIER_KEY=fake-verifier-secret-key-77\n"
        "DESK_VERIFIER_KEY_HOSTS=club.test.example\n"));
    CHECK_EQ_I64(test, desk_root_open_app(&args_kit.world, &args_kit.app, &args_kit.memory, &args_kit.settings),
                 DESK_APP_E_SECRETS);
}

CTEST_SUITE("desk_root_args",
            {"desk_root_parse_valid_settings", t_desk_root_parse_valid_settings},
            {"desk_root_takes_a_reader_socket_once", t_desk_root_takes_a_reader_socket_once},
            {"desk_root_takes_a_guest_folder_once", t_desk_root_takes_a_guest_folder_once},
            {"desk_root_refuses_a_guest_folder_with_a_control_byte", t_desk_root_refuses_a_guest_folder_with_a_control_byte},
            {"desk_root_refuses_bad_settings_before_open", t_desk_root_refuses_bad_settings_before_open},
            {"desk_root_refuses_bad_credentials_file", t_desk_root_refuses_bad_credentials_file})
