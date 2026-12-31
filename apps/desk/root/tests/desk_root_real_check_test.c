#include <string.h>

#include "apps/desk/root/tests/desk_root_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"

enum { REAL_CROP_BYTES = 12, REAL_HEX = 64, REAL_TURNS = 90 };

typedef struct real_colour {
    uint8_t red;
    uint8_t green;
    uint8_t blue;
} real_colour;

static desk_root_kit real_kit;
static char real_book[2048];
static char real_settings[1024];
static char real_status[DESK_CTL_STATUS_BUF_MAX];
static desk_ctl_parsed real_old_build;
static size_t real_book_bytes;

static const real_colour real_shown = {0x12u, 0x34u, 0x56u};
static const real_colour real_other = {0x92u, 0x34u, 0x56u};

static const char real_book_head[] =
    "playbook real_check 1 1280 800\n"
    "host form.test.example\n"
    "precond session_alive\n"
    "landmark home_screen\n"
    "control send_btn 10,20,30,40 none none Send\n"
    "screen home_screen\n"
    "check home_screen crop 1,1,2,2 ";

static const char real_book_tail[] =
    " 2 24\n"
    "check home_screen model 0,0,1280,800 session_alive\n"
    "step 1 wait home_screen home_screen 2000\n"
    "step 2 move send_btn home_screen 2000\n"
    "step 3 click send_btn home_screen 2000\n"
    "preview 0,0,1280,800 preview_matches title\n"
    "gate 3 send_btn submit_ready\n"
    "readback home_screen readback_outcome 1000\n";

static const char real_two_middle[] =
    " 2 24\n"
    "check home_screen model 0,0,1280,800 session_alive\n"
    "screen other_screen\n"
    "check other_screen crop 1,1,2,2 ";

static const char real_two_tail[] =
    " 2 24\n"
    "check other_screen model 0,0,1280,800 session_alive\n"
    "step 1 wait other_screen other_screen 2000\n"
    "step 2 wait home_screen home_screen 2000\n"
    "step 3 move send_btn home_screen 2000\n"
    "step 4 click send_btn home_screen 2000\n"
    "preview 0,0,1280,800 preview_matches title\n"
    "gate 4 send_btn submit_ready\n"
    "readback home_screen readback_outcome 1000\n";

static const char real_model_book[] =
    "playbook real_check 1 1280 800\n"
    "host form.test.example\n"
    "precond session_alive\n"
    "landmark home_screen\n"
    "control send_btn 10,20,30,40 none none Send\n"
    "screen home_screen\n"
    "check home_screen model 0,0,1280,800 session_alive\n"
    "step 1 wait home_screen home_screen 2000\n"
    "step 2 move send_btn home_screen 2000\n"
    "step 3 click send_btn home_screen 2000\n"
    "preview 0,0,1280,800 preview_matches title\n"
    "gate 3 send_btn submit_ready\n"
    "readback home_screen readback_outcome 1000\n";

static bool real_put(simfs_t *folder, const char *name, core_str_t bytes) {
    ports_kfs_t port = simfs_port(folder);
    return port.ops->replace(port.ctx, core_str_from_cstr(name), (ports_bytes_t){bytes.ptr, bytes.len}, 0600u) == PORTS_KFS_OK;
}

static bool real_hex(const void *bytes, size_t len, char hex[REAL_HEX + 1]) {
    uint8_t digest[SHA256_BYTES];
    memset(hex, 0, REAL_HEX + 1u);
    if (!sha256_of(bytes, len, digest)) return false;
    desk_ctl_hex_lower(digest, sizeof digest, hex);
    return true;
}

static bool real_put_crop(const real_colour *colour, char hex[REAL_HEX + 1]) {
    uint8_t pixels[REAL_CROP_BYTES];
    for (uint32_t offset = 0u; offset < REAL_CROP_BYTES; offset += 3u) memcpy(pixels + offset, colour, 3u);
    return real_hex(pixels, sizeof pixels, hex) && real_put(&real_kit.blob_fs, hex, (core_str_t){(const char *)pixels, sizeof pixels});
}

static bool real_put_book(const real_colour *colour, char hex[REAL_HEX + 1]) {
    core_buf_t out;
    char crop[REAL_HEX + 1];
    if (!real_put_crop(colour, crop) || !core_buf_init(&out, real_book, sizeof real_book)) return false;
    core_buf_put_str(&out, core_str_from_cstr(real_book_head));
    core_buf_put_str(&out, core_str_from_cstr(crop));
    core_buf_put_str(&out, core_str_from_cstr(real_book_tail));
    return !core_buf_overflow(&out) && real_hex(real_book, core_buf_len(&out), hex) &&
           real_put(&real_kit.settings_fs, "real.pb", core_buf_str(&out));
}

static bool real_put_two_screens(const real_colour *home, const real_colour *other, char hex[REAL_HEX + 1]) {
    core_buf_t out;
    char crop[REAL_HEX + 1];
    if (!real_put_crop(home, crop) || !core_buf_init(&out, real_book, sizeof real_book)) return false;
    core_buf_put_str(&out, core_str_from_cstr(real_book_head));
    core_buf_put_str(&out, core_str_from_cstr(crop));
    core_buf_put_str(&out, core_str_from_cstr(real_two_middle));
    if (!real_put_crop(other, crop)) return false;
    core_buf_put_str(&out, core_str_from_cstr(crop));
    core_buf_put_str(&out, core_str_from_cstr(real_two_tail));
    real_book_bytes = core_buf_len(&out);
    return !core_buf_overflow(&out) && real_hex(real_book, core_buf_len(&out), hex) &&
           real_put(&real_kit.settings_fs, "real.pb", core_buf_str(&out));
}

static void real_put_line(core_buf_t *out, const char *before, const char *hex, const char *after) {
    if (hex == NULL) return;
    core_buf_put_str(out, core_str_from_cstr(before));
    core_buf_put_str(out, core_str_from_cstr(hex));
    core_buf_put_str(out, core_str_from_cstr(after));
}

static bool real_put_settings_of(const char *playbook, const char *landmark) {
    core_buf_t out;
    if (!core_buf_init(&out, real_settings, sizeof real_settings)) return false;
    core_buf_put_str(&out, core_str_from_cstr("site 1 site_alpha\nsite_rest 3600 0 0\nconsole_settings 10 0\ninput_caps 64 5 2\n"
                                              "input_frame 1280 800\ninput_seed 42\nscreen_size 1280 800\n"));
    real_put_line(&out, "playbook real.pb ", playbook, "\n");
    real_put_line(&out, "console_landmark 1 ", landmark, " 1\n");
    return !core_buf_overflow(&out) && real_put(&real_kit.settings_fs, "desk.cfg", core_buf_str(&out));
}

static void real_allow(uint32_t row, const char *path) {
    desk_kit_stat_entry *entry = &real_kit.stat_rows[row];
    entry->used = 1u;
    entry->result = DESK_CTL_STAT_REGULAR;
    entry->info = (desk_ctl_stat_info){.owner_uid = DESK_KIT_LOCK_UID, .mode = 0600u, .mtime_sec = 1};
    memcpy(entry->path, path, strlen(path) + 1u);
}

static void real_places(void) {
    desk_kit_reset(&real_kit, 1800000000);
    real_kit.settings.settings_full = core_str_from_cstr("/etc/desk/desk.cfg");
    real_kit.settings.settings_dir = core_str_from_cstr("/etc/desk");
    real_kit.settings.settings_file = core_str_from_cstr("desk.cfg");
    real_kit.settings.status_dir = core_str_from_cstr("/run/desk");
    real_kit.settings.status_file = core_str_from_cstr("desk.status");
    real_kit.settings.owner_uid = DESK_KIT_LOCK_UID;
    real_kit.settings.has_owner_uid = 1u;
    real_allow(0u, "/etc/desk/desk.cfg");
    real_allow(1u, "/etc/desk/real.pb");
}

static bool real_open(void) {
    if (!desk_kit_start(&real_kit)) return false;
    if (desk_root_open_ctl(&real_kit.world, &real_kit.app, &real_kit.ctl, &real_kit.settings) != DESK_APP_OK) return false;
    desk_kit_show_one_colour(&real_kit);
    desk_kit_bring_qmp_up(&real_kit);
    return true;
}

static bool real_start(const char *hex) {
    return real_put_settings_of(hex, hex) && real_open();
}

static bool real_begin(const real_colour *colour) {
    char hex[REAL_HEX + 1];
    real_places();
    return real_put_book(colour, hex) && real_start(hex);
}

static bool real_begin_other_first(const real_colour *home, const real_colour *other) {
    char hex[REAL_HEX + 1];
    real_places();
    return real_put_two_screens(home, other, hex) && real_start(hex);
}

static bool real_begin_model_only(void) {
    char hex[REAL_HEX + 1];
    core_str_t book = core_str_from_cstr(real_model_book);
    real_places();
    return real_hex(book.ptr, book.len, hex) && real_put(&real_kit.settings_fs, "real.pb", book) && real_start(hex);
}

static bool real_status_says(const char *line) {
    ports_kfs_t port = simfs_port(&real_kit.status_fs);
    size_t len = 0u;
    if (port.ops->read_all(port.ctx, core_str_from_cstr("desk.status"), (ports_room_t){real_status, sizeof real_status}, &len) != PORTS_KFS_OK) return false;
    return desk_kit_has_bytes(real_status, len, line);
}

static bool real_turns(void) {
    for (uint32_t turn = 0u; turn < REAL_TURNS && desk_app_host_locked(&real_kit.app); turn++) {
        simclock_advance(&real_kit.clock, 1000u);
        desk_app_rc done = desk_root_turn_ctl(&real_kit.app, &real_kit.ctl);
        if (done != DESK_APP_OK && done != DESK_APP_E_LOW_SPACE) return false;
    }
    return true;
}

static bool real_old_push(uint16_t kind, const void *payload, uint32_t bytes) {
    return desk_app_enqueue_host(&real_kit.app, kind, payload, bytes);
}

static bool real_old_second_site(const guest_console_landmark_set *first) {
    guest_console_landmark_set second = *first;
    second.site_id = 2u;
    return real_old_push(GUEST_CONSOLE_LANDMARK_SET, &second, sizeof second);
}

static bool real_old_landmark(const uint8_t hash[WORK_HASH_BYTES]) {
    guest_console_settings_set timing = {.probe_limit_ticks = 10u, .rest_ticks = 0u};
    guest_screen_size_set size = {.width = 1280u, .height = 800u};
    guest_console_landmark_set bound = {.landmark_code = 1u, .site_id = DESK_KIT_SITE_ID};
    memcpy(bound.playbook_hash, hash, sizeof bound.playbook_hash);
    return real_old_push(GUEST_CONSOLE_SETTINGS_SET, &timing, sizeof timing) &&
           real_old_push(GUEST_SCREEN_SIZE_SET, &size, sizeof size) &&
           real_old_push(GUEST_CONSOLE_LANDMARK_SET, &bound, sizeof bound) && real_old_second_site(&bound);
}

static bool real_old_pictures(void) {
    uint32_t tail = (uint32_t)real_old_build.screen_checks_hdr.record_count * WORK_SCREEN_CHECK_BYTES;
    memcpy(real_kit.pack_buf, &real_old_build.screen_checks_hdr, WORK_SCREEN_CHECKS_LOADED_BYTES);
    memcpy(real_kit.pack_buf + WORK_SCREEN_CHECKS_LOADED_BYTES, real_old_build.screen_checks, tail);
    return tail != 0u && real_old_push(WORK_SCREEN_CHECKS_LOADED, real_kit.pack_buf, WORK_SCREEN_CHECKS_LOADED_BYTES + tail);
}

static bool real_old_playbook(void) {
    uint8_t hash[SHA256_BYTES];
    desk_ctl_parse_err err = {0};
    desk_pb_input input = {{real_book, real_book_bytes}, hash, &real_kit.ctl.playbook_scratch};
    uint32_t packed;
    memset(&real_old_build, 0, sizeof real_old_build);
    if (!sha256_of(real_book, real_book_bytes, hash) || desk_pb_convert_file(&input, &real_old_build, &err)) return false;
    if (strcmp(err.reason, "landmark check looks at: other_screen") != 0) return false;
    if (!desk_pb_fill_screen_checks(input.scratch, hash, &real_old_build, &err)) return false;
    packed = run_pack_playbook(&real_old_build.playbook_hdr, real_old_build.playbook_steps, real_kit.pack_buf, sizeof real_kit.pack_buf);
    return packed != 0u && real_old_push(WORK_PLAYBOOK_LOADED, real_kit.pack_buf, packed) && real_old_pictures() && real_old_landmark(hash);
}

static bool real_log_of_an_older_build(char hex[REAL_HEX + 1]) {
    real_places();
    if (!real_put_two_screens(&real_other, &real_shown, hex) || !desk_kit_start(&real_kit)) return false;
    desk_kit_show_one_colour(&real_kit);
    desk_kit_bring_qmp_up(&real_kit);
    return real_old_playbook() && desk_kit_run_turns(&real_kit, REAL_TURNS, 1000u);
}

static bool real_open_again(void) {
    desk_kit_stop(&real_kit);
    memset(&real_kit.app, 0, sizeof real_kit.app);
    real_kit.qmp_send_seen = 0u;
    real_kit.qmp_recv_seen = 0u;
    return real_open();
}

static bool real_seconds(uint32_t count) {
    for (uint32_t second = 0u; second < count; second++) {
        simclock_advance(&real_kit.clock, 1000u);
        desk_app_rc done = desk_root_turn_ctl(&real_kit.app, &real_kit.ctl);
        if (done != DESK_APP_OK && done != DESK_APP_E_LOW_SPACE) return false;
    }
    return true;
}

static bool real_person_comes_and_goes(void) {
    real_kit.lock_file_present = 1u;
    if (!real_seconds(5u)) return false;
    real_kit.lock_file_present = 0u;
    return real_seconds(REAL_TURNS);
}

static void real_expect_no_landmark(ctest_t *test) {
    CHECK(test, desk_app_host_locked(&real_kit.app));
    CHECK(test, real_status_says("console_lock_reason=no_landmark\n"));
    CHECK(test, real_status_says("\nlandmark_check=none\n"));
}

static void t_the_right_picture_opens_the_console_by_itself(ctest_t *test) {
    CHECK(test, real_begin(&real_shown));
    CHECK(test, desk_app_host_locked(&real_kit.app));
    CHECK(test, real_turns());
    CHECK_EQ_STR(test, real_kit.ctl.settings_error_reason, "");
    CHECK(test, desk_kit_count_qmp_substr(&real_kit, "\"screendump\"") >= 1u);
    CHECK(test, !desk_app_host_locked(&real_kit.app));
    CHECK_EQ_U64(test, real_kit.verifier_calls, 0);
    CHECK(test, real_status_says("\nlandmark_check=picture\n"));
}

static void t_another_picture_keeps_it_locked(ctest_t *test) {
    CHECK(test, real_begin(&real_other));
    CHECK(test, real_turns());
    CHECK_EQ_STR(test, real_kit.ctl.settings_error_reason, "");
    CHECK(test, desk_kit_count_qmp_substr(&real_kit, "\"screendump\"") >= 1u);
    CHECK(test, desk_app_host_locked(&real_kit.app));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&real_kit, "input-send-event"), 0);
    CHECK_EQ_U64(test, real_kit.verifier_calls, 0);
}

static void t_the_picture_of_another_screen_never_opens_the_console(ctest_t *test) {
    CHECK(test, real_begin_other_first(&real_other, &real_shown));
    CHECK(test, real_turns());
    CHECK(test, desk_app_host_locked(&real_kit.app));
    CHECK_EQ_STR(test, real_kit.ctl.settings_error_reason, "landmark check looks at: other_screen");
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&real_kit, "input-send-event"), 0);
}

static void t_a_landmark_nobody_looks_at_is_named(ctest_t *test) {
    CHECK(test, real_begin_other_first(&real_shown, &real_other));
    CHECK(test, real_turns());
    CHECK(test, desk_app_host_locked(&real_kit.app));
    CHECK(test, real_status_says("settings_error_reason=landmark check looks at: other_screen\n"));
    CHECK(test, real_status_says("\nlandmark_check=none\n"));
}

static void t_a_landmark_without_a_picture_says_that_only_a_model_opens_it(ctest_t *test) {
    CHECK(test, real_begin_model_only());
    CHECK(test, real_turns());
    CHECK(test, desk_app_host_locked(&real_kit.app));
    CHECK_EQ_STR(test, real_kit.ctl.settings_error_reason, "");
    CHECK(test, real_status_says("\nlandmark_check=only a model can answer, without one the console stays locked\n"));
}

static void t_a_refused_playbook_takes_back_the_landmark_the_log_holds(ctest_t *test) {
    char hex[REAL_HEX + 1];
    CHECK(test, real_log_of_an_older_build(hex));
    CHECK(test, !desk_app_host_locked(&real_kit.app));
    for (uint32_t start = 0u; start < 2u; start++) {
        CHECK(test, real_put_settings_of(hex, hex) && real_open_again());
        CHECK(test, real_seconds(REAL_TURNS));
        CHECK(test, real_status_says("settings_error_reason=landmark check looks at: other_screen\n"));
        real_expect_no_landmark(test);
        CHECK(test, real_person_comes_and_goes());
        real_expect_no_landmark(test);
    }
    CHECK_EQ_U64(test, real_kit.verifier_calls, 0);
}

static void real_correct_the_playbook(ctest_t *test) {
    char hex[REAL_HEX + 1];
    CHECK(test, real_put_book(&real_shown, hex) && real_put_settings_of(hex, hex));
    CHECK(test, real_seconds(REAL_TURNS));
    CHECK(test, !desk_app_host_locked(&real_kit.app));
    CHECK(test, real_status_says("\nlandmark_check=picture\n"));
}

static void t_the_corrected_playbook_opens_the_console_again(ctest_t *test) {
    char hex[REAL_HEX + 1];
    CHECK(test, real_log_of_an_older_build(hex));
    CHECK(test, real_put_settings_of(hex, hex) && real_open_again());
    CHECK(test, real_seconds(5u));
    real_expect_no_landmark(test);
    real_correct_the_playbook(test);
    CHECK(test, real_open_again());
    CHECK(test, real_person_comes_and_goes());
    CHECK(test, !desk_app_host_locked(&real_kit.app));
}

static void t_a_landmark_that_no_setting_names_any_more_is_taken_back(ctest_t *test) {
    char hex[REAL_HEX + 1];
    CHECK(test, real_log_of_an_older_build(hex));
    CHECK(test, real_put_settings_of(NULL, NULL) && real_open_again());
    CHECK(test, real_person_comes_and_goes());
    CHECK(test, real_status_says("settings_error_reason=none\n"));
    real_expect_no_landmark(test);
}

static void t_a_start_without_a_settings_file_takes_it_back(ctest_t *test) {
    char hex[REAL_HEX + 1];
    CHECK(test, real_log_of_an_older_build(hex));
    real_kit.settings.settings_full = (core_str_t){NULL, 0u};
    CHECK(test, real_open_again());
    CHECK(test, real_person_comes_and_goes());
    real_expect_no_landmark(test);
}

static void t_a_landmark_of_a_playbook_that_is_not_loaded_is_refused(ctest_t *test) {
    char hex[REAL_HEX + 1];
    CHECK(test, real_log_of_an_older_build(hex));
    CHECK(test, real_put_settings_of(NULL, hex) && real_open_again());
    CHECK(test, real_person_comes_and_goes());
    CHECK(test, real_status_says("settings_error_reason=landmark of a playbook that is not loaded: site 1\n"));
    real_expect_no_landmark(test);
}

static void t_a_landmark_of_an_unknown_playbook_says_that_nothing_opens_it(ctest_t *test) {
    char hex[REAL_HEX + 1];
    real_places();
    CHECK(test, real_hex("nowhere", 7u, hex) && real_put_settings_of(NULL, hex) && real_open());
    CHECK(test, real_seconds(REAL_TURNS));
    CHECK(test, desk_app_host_locked(&real_kit.app));
    CHECK(test, real_status_says("\nlandmark_check=no loaded playbook checks it, the console stays locked\n"));
}

CTEST_SUITE("desk_root_real_check",
            {"a_refused_playbook_takes_back_the_landmark_the_log_holds",
             t_a_refused_playbook_takes_back_the_landmark_the_log_holds},
            {"the_corrected_playbook_opens_the_console_again",
             t_the_corrected_playbook_opens_the_console_again},
            {"a_landmark_that_no_setting_names_any_more_is_taken_back", t_a_landmark_that_no_setting_names_any_more_is_taken_back},
            {"a_start_without_a_settings_file_takes_it_back", t_a_start_without_a_settings_file_takes_it_back},
            {"a_landmark_of_a_playbook_that_is_not_loaded_is_refused", t_a_landmark_of_a_playbook_that_is_not_loaded_is_refused},
            {"a_landmark_of_an_unknown_playbook_says_that_nothing_opens_it",
             t_a_landmark_of_an_unknown_playbook_says_that_nothing_opens_it},
            {"the_right_picture_opens_the_console_by_itself", t_the_right_picture_opens_the_console_by_itself},
            {"another_picture_keeps_it_locked", t_another_picture_keeps_it_locked},
            {"the_picture_of_another_screen_never_opens_the_console", t_the_picture_of_another_screen_never_opens_the_console},
            {"a_landmark_nobody_looks_at_is_named", t_a_landmark_nobody_looks_at_is_named},
            {"a_landmark_without_a_picture_says_that_only_a_model_opens_it", t_a_landmark_without_a_picture_says_that_only_a_model_opens_it})
