#include <string.h>

#include "apps/desk/root/tests/desk_root_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"

static desk_root_kit keys_kit;
static char keys_pb_buf[4096];
static char keys_cfg_buf[4096];
static char keys_job_buf[1024];
static playbook_t keys_pb_scratch;
static desk_ctl_parsed keys_parsed;
static desk_ctl_parse_err keys_err;

static const char desk_keys_ok_json[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
    "\"{\\\"status\\\":\\\"ok\\\"}\"}]}}";

static void desk_keys_set_stat(const char *path, uint32_t uid, uint32_t mode) {
    desk_kit_stat_entry *slot = NULL;
    for (uint32_t idx = 0u; idx < DESK_KIT_STAT_MAX; idx++) {
        if (keys_kit.stat_rows[idx].used != 0u && strcmp(keys_kit.stat_rows[idx].path, path) == 0) {
            slot = &keys_kit.stat_rows[idx];
            break;
        }
        if (slot == NULL && keys_kit.stat_rows[idx].used == 0u) slot = &keys_kit.stat_rows[idx];
    }
    if (slot == NULL) return;
    slot->used = 1u;
    slot->result = DESK_CTL_STAT_REGULAR;
    slot->info.owner_uid = uid;
    slot->info.mode = mode;
    slot->info.mtime_sec++;
    memset(slot->path, 0, sizeof slot->path);
    memcpy(slot->path, path, strlen(path));
}

static bool desk_keys_put_file(simfs_t *sim, const char *name, const char *text) {
    ports_kfs_t port = simfs_port(sim);
    return port.ops->replace(port.ctx, core_str_from_cstr(name), (ports_bytes_t){text, strlen(text)}, 0600u) == PORTS_KFS_OK;
}

static bool desk_keys_build_pb(const char *key_name) {
    core_buf_t out;
    if (!core_buf_init(&out, keys_pb_buf, sizeof keys_pb_buf)) return false;
    core_buf_put_str(&out, core_str_from_cstr(
        "playbook keys_test 1 1280 800\nhost site-alpha.test.example\n"
        "precond session_alive\nprecond console_unlocked\nlandmark ready_home\n"
        "control submit_btn 800,600,160,40 none none Publish\n"
        "screen ready_home\ncheck ready_home model 0,0,1280,800 session_alive\n"
        "screen done_home\ncheck done_home model 0,0,1280,800 screen_matches\n"
        "step 1 key "));
    core_buf_put_str(&out, core_str_from_cstr(key_name));
    core_buf_put_str(&out, core_str_from_cstr(
        " ready_home 10000\nstep 2 move submit_btn ready_home 5000\n"
        "step 3 click submit_btn done_home 5000\n"
        "preview 0,0,1280,800 preview_matches title\n"
        "gate 3 submit_btn submit_ready\nreadback done_home readback_outcome 5000\n"));
    return !core_buf_overflow(&out);
}

static bool desk_keys_build_job_json(const char *pb_hex, char out_buf[1024]) {
    core_buf_t out;
    if (!core_buf_init(&out, out_buf, 1024u)) return false;
    core_buf_put_str(&out, core_str_from_cstr(
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
        "\"{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"0102030405060708090a0b0c0d0e0f10\\\","
        "\\\"pub_id\\\":\\\"1112131415161718191a1b1c1d1e1f20\\\",\\\"playbook_hash\\\":\\\""));
    core_buf_put_str(&out, core_str_from_cstr(pb_hex));
    core_buf_put_str(&out, core_str_from_cstr(
        "\\\",\\\"content_hash\\\":\\\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\\\","
        "\\\"lease_seq\\\":31,\\\"lease_end_utc\\\":1800003600,\\\"site_id\\\":1,"
        "\\\"flags\\\":0,\\\"text\\\":\\\"sample notice\\\",\\\"images\\\":[]}\"}]}}"));
    return !core_buf_overflow(&out);
}

static bool desk_keys_setup_pb(const char *key_name, char pb_hex[65]) {
    uint8_t digest[32];
    core_buf_t cfg;
    desk_kit_reset(&keys_kit, 1800000000);
    keys_kit.settings.settings_full = core_str_from_cstr("/etc/desk/desk.cfg");
    keys_kit.settings.settings_dir = core_str_from_cstr("/etc/desk");
    keys_kit.settings.settings_file = core_str_from_cstr("desk.cfg");
    keys_kit.settings.owner_uid = DESK_KIT_LOCK_UID;
    keys_kit.settings.has_owner_uid = 1u;
    if (!desk_keys_build_pb(key_name) || !sha256_of(keys_pb_buf, strlen(keys_pb_buf), digest)) return false;
    desk_ctl_hex_lower(digest, 32u, pb_hex);
    pb_hex[64] = '\0';
    if (!core_buf_init(&cfg, keys_cfg_buf, sizeof keys_cfg_buf)) return false;
    core_buf_put_str(&cfg, core_str_from_cstr("site 1 site_alpha\nplaybook keys.pb "));
    core_buf_put_str(&cfg, core_str_from_cstr(pb_hex));
    core_buf_put_str(&cfg, core_str_from_cstr("\nclub_config club.test.example /mcp DESK_CLUB_TOKEN 0 5 300 10000\n"
                                              "console_settings 10 0\nconsole_landmark 1 "));
    core_buf_put_str(&cfg, core_str_from_cstr(pb_hex));
    core_buf_put_str(&cfg, core_str_from_cstr(" 1\ninput_caps 64 5 2\ninput_frame 1280 800\n"
                                              "input_seed 42\nscreen_size 1280 800\nverify_timeout 5\n"));
    if (core_buf_overflow(&cfg)) return false;
    if (!desk_keys_put_file(&keys_kit.settings_fs, "keys.pb", keys_pb_buf)) return false;
    if (!desk_keys_put_file(&keys_kit.settings_fs, "desk.cfg", keys_cfg_buf)) return false;
    desk_keys_set_stat("/etc/desk/keys.pb", DESK_KIT_LOCK_UID, 0600u);
    desk_keys_set_stat("/etc/desk/desk.cfg", DESK_KIT_LOCK_UID, 0600u);
    return desk_root_open_app(&keys_kit.world, &keys_kit.app, &keys_kit.memory, &keys_kit.settings) == DESK_APP_OK &&
           desk_root_open_ctl(&keys_kit.world, &keys_kit.app, &keys_kit.ctl, &keys_kit.settings) == DESK_APP_OK;
}

static bool desk_keys_run_one(const char *key_name, const char *job_json) {
    char pb_hex[65];
    desk_kit_club_reply job_rep;
    desk_kit_club_reply ack_rep = {HTTPS_ANSWERED, 200u, 1u, 0u, desk_keys_ok_json};
    (void)job_json;
    if (!desk_keys_setup_pb(key_name, pb_hex) || !desk_keys_build_job_json(pb_hex, keys_job_buf)) return false;
    job_rep = (desk_kit_club_reply){HTTPS_ANSWERED, 200u, 1u, 0u, keys_job_buf};
    desk_kit_queue_club(&keys_kit, &job_rep);
    desk_kit_queue_club(&keys_kit, &ack_rep);
    for (uint32_t turn = 0u; turn < 20u; turn++) {
        simclock_advance(&keys_kit.clock, 100u);
        if (desk_root_turn_ctl(&keys_kit.app, &keys_kit.ctl) != DESK_APP_OK) return false;
    }
    desk_kit_bring_qmp_up(&keys_kit);
    keys_kit.auto_answer_landmark = 1u;
    keys_kit.auto_answer_verifier = 1u;
    keys_kit.auto_answer_preview = 1u;
    keys_kit.auto_answer_readback = 1u;
    keys_kit.auto_rb_live = 1u;
    for (uint32_t turn = 0u; turn < 300u; turn++) {
        simclock_advance(&keys_kit.clock, 250u);
        desk_kit_answer_pending(&keys_kit);
        if (desk_root_turn_ctl(&keys_kit.app, &keys_kit.ctl) != DESK_APP_OK) return false;
        if (keys_kit.qmp_cmd_count >= 12u) break;
    }
    return true;
}

static size_t desk_keys_find_from(size_t start, const char *needle) {
    size_t nlen = strlen(needle);
    size_t total = strlen(keys_kit.qmp_record);
    for (size_t pos = start; pos + nlen <= total; pos++) {
        if (memcmp(keys_kit.qmp_record + pos, needle, nlen) == 0) return pos;
    }
    return SIZE_MAX;
}

static bool desk_keys_check_qmp_pair(const char *qcode) {
    char down_pat[64];
    char up_pat[64];
    size_t pos_down;
    size_t pos_up;
    core_buf_t buf;
    if (!core_buf_init(&buf, down_pat, sizeof down_pat)) return false;
    core_buf_put_str(&buf, core_str_from_cstr("{\"type\":\"qcode\",\"data\":\""));
    core_buf_put_str(&buf, core_str_from_cstr(qcode));
    core_buf_put_str(&buf, core_str_from_cstr("\"},\"down\":true"));
    if (core_buf_overflow(&buf) || !core_buf_init(&buf, up_pat, sizeof up_pat)) return false;
    core_buf_put_str(&buf, core_str_from_cstr("{\"type\":\"qcode\",\"data\":\""));
    core_buf_put_str(&buf, core_str_from_cstr(qcode));
    core_buf_put_str(&buf, core_str_from_cstr("\"},\"down\":false"));
    if (core_buf_overflow(&buf)) return false;
    pos_down = desk_keys_find_from(0u, down_pat);
    pos_up = pos_down == SIZE_MAX ? SIZE_MAX : desk_keys_find_from(pos_down + 1u, up_pat);
    return pos_down != SIZE_MAX && pos_up != SIZE_MAX && pos_up > pos_down;
}

static size_t desk_keys_find_after(size_t start, const char *needle) {
    if (start == SIZE_MAX) return SIZE_MAX;
    return desk_keys_find_from(start, needle);
}

static void t_desk_keys_shift_tab_exact_qmp_order(ctest_t *test) {
    size_t shift_down;
    size_t tab_down;
    size_t tab_up;
    size_t shift_up;
    CHECK(test, desk_keys_run_one("Shift+Tab", NULL));
    shift_down = desk_keys_find_from(0u, "{\"type\":\"qcode\",\"data\":\"shift\"},\"down\":true");
    tab_down = desk_keys_find_after(shift_down, "{\"type\":\"qcode\",\"data\":\"tab\"},\"down\":true");
    tab_up = desk_keys_find_after(tab_down, "{\"type\":\"qcode\",\"data\":\"tab\"},\"down\":false");
    shift_up = desk_keys_find_after(tab_up, "{\"type\":\"qcode\",\"data\":\"shift\"},\"down\":false");
    CHECK(test, shift_down < tab_down);
    CHECK(test, tab_down < tab_up);
    CHECK(test, tab_up < shift_up);
    CHECK(test, shift_up != SIZE_MAX);
    CHECK(test, !desk_app_keys_any(&keys_kit.app.mon_keys_down));
}

static void t_desk_keys_all_seven_single_keys_exact_qmp(ctest_t *test) {
    static const char *const names[7] = {"Enter", "Tab", "Escape", "Backspace", "ArrowDown", "ArrowUp", "Space"};
    static const char *const qcodes[7] = {"ret", "tab", "esc", "backspace", "down", "up", "spc"};
    for (uint32_t idx = 0u; idx < 7u; idx++) {
        CHECK(test, desk_keys_run_one(names[idx], NULL));
        CHECK(test, desk_keys_check_qmp_pair(qcodes[idx]));
        CHECK(test, !desk_app_keys_any(&keys_kit.app.mon_keys_down));
    }
}

static bool desk_keys_setup_unlocked_qmp(void) {
    desk_kit_reset(&keys_kit, 1800000000);
    if (!desk_kit_start(&keys_kit)) return false;
    if (!desk_kit_configure_desk(&keys_kit)) return false;
    desk_kit_bring_qmp_up(&keys_kit);
    keys_kit.auto_answer_landmark = 1u;
    if (!desk_kit_run_turns(&keys_kit, 6u, 100u) || !desk_kit_finish_start(&keys_kit)) return false;
    return !desk_app_host_locked(&keys_kit.app);
}

static bool desk_keys_press_chord(void) {
    desk_app_mon_req shift_req = {.kind = DESK_MON_KEY, .button_or_pressed = 1u, .key_or_pad = GUEST_KEY_SHIFT, .request_id = 10u};
    desk_app_mon_req tab_req = {.kind = DESK_MON_KEY, .button_or_pressed = 1u, .key_or_pad = GUEST_KEY_TAB, .request_id = 11u};
    if (!desk_app_enqueue_mon(&keys_kit.app, &shift_req) || !desk_app_enqueue_mon(&keys_kit.app, &tab_req)) return false;
    for (uint32_t turn = 0u; turn < 6u; turn++) {
        if (desk_app_turn(&keys_kit.app) != DESK_APP_OK) return false;
        simclock_advance(&keys_kit.clock, 50u);
    }
    return desk_app_keys_any(&keys_kit.app.mon_keys_down);
}

static void t_desk_keys_release_on_run_stop_before_next(ctest_t *test) {
    desk_app_mon_req after_req = {.kind = DESK_MON_KEY, .button_or_pressed = 1u, .key_or_pad = GUEST_KEY_ENTER, .request_id = 12u};
    size_t tab_up;
    size_t shift_up;
    size_t ret_down;
    CHECK(test, desk_keys_setup_unlocked_qmp());
    CHECK(test, desk_keys_press_chord());
    desk_app_queue_cancel_monitor(&keys_kit.app);
    CHECK(test, desk_app_enqueue_mon(&keys_kit.app, &after_req));
    for (uint32_t turn = 0u; turn < 12u; turn++) {
        CHECK(test, desk_app_turn(&keys_kit.app) == DESK_APP_OK);
    }
    CHECK_EQ_U64(test, keys_kit.app.mon_keys_down.words[0], UINT64_C(1) << 48);
    CHECK_EQ_U64(test, keys_kit.app.mon_keys_down.words[1], 0u);
    tab_up = desk_keys_find_from(0u, "{\"type\":\"qcode\",\"data\":\"tab\"},\"down\":false");
    shift_up = desk_keys_find_after(tab_up, "{\"type\":\"qcode\",\"data\":\"shift\"},\"down\":false");
    ret_down = desk_keys_find_after(shift_up, "{\"type\":\"qcode\",\"data\":\"ret\"},\"down\":true");
    CHECK(test, tab_up < shift_up);
    CHECK(test, shift_up < ret_down);
    CHECK(test, ret_down != SIZE_MAX);
}

static void t_desk_keys_release_on_lock(ctest_t *test) {
    uint32_t count_locked;
    CHECK(test, desk_keys_setup_unlocked_qmp());
    CHECK(test, desk_keys_press_chord());
    keys_kit.lock_file_present = 1u;
    CHECK(test, desk_kit_run_turns(&keys_kit, 4u, 1000u));
    count_locked = desk_kit_count_qmp_substr(&keys_kit, "input-send-event");
    CHECK(test, desk_kit_run_turns(&keys_kit, 3u, 1000u));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&keys_kit, "input-send-event"), count_locked);
    keys_kit.lock_file_present = 0u;
    CHECK(test, desk_kit_run_turns(&keys_kit, 10u, 1000u));
    CHECK(test, !desk_app_keys_any(&keys_kit.app.mon_keys_down));
}

static void desk_keys_check_shift_released_before_next(ctest_t *test) {
    size_t shift_up = desk_keys_find_from(0u, "{\"type\":\"qcode\",\"data\":\"shift\"},\"down\":false");
    size_t ret_down = desk_keys_find_after(shift_up, "{\"type\":\"qcode\",\"data\":\"ret\"},\"down\":true");
    CHECK(test, shift_up < ret_down);
    CHECK(test, ret_down != SIZE_MAX);
}

static void t_desk_keys_release_right_alt_on_lock(ctest_t *test) {
    desk_app_mon_req alt_req = {.kind = DESK_MON_KEY, .button_or_pressed = 1u, .key_or_pad = GUEST_KEY_ALT_RIGHT,
                                .request_id = 30u};
    CHECK(test, desk_keys_setup_unlocked_qmp());
    CHECK(test, desk_app_enqueue_mon(&keys_kit.app, &alt_req));
    CHECK(test, desk_kit_run_turns(&keys_kit, 4u, 50u));
    CHECK_EQ_U64(test, keys_kit.app.mon_keys_down.words[0], 0u);
    CHECK_EQ_U64(test, keys_kit.app.mon_keys_down.words[1], 1u);
    keys_kit.lock_file_present = 1u;
    CHECK(test, desk_kit_run_turns(&keys_kit, 4u, 1000u));
    keys_kit.lock_file_present = 0u;
    CHECK(test, desk_kit_run_turns(&keys_kit, 10u, 1000u));
    CHECK(test, !desk_app_keys_any(&keys_kit.app.mon_keys_down));
    CHECK(test, desk_keys_find_from(0u, "{\"type\":\"qcode\",\"data\":\"alt_r\"},\"down\":false") != SIZE_MAX);
}

static bool desk_keys_hold(uint16_t key_code, uint64_t request_id) {
    desk_app_mon_req req = {.kind = DESK_MON_KEY, .button_or_pressed = 1u, .key_or_pad = key_code,
                            .request_id = request_id};
    if (!desk_app_enqueue_mon(&keys_kit.app, &req)) return false;
    if (!desk_kit_run_turns(&keys_kit, 4u, 50u)) return false;
    return desk_app_keys_any(&keys_kit.app.mon_keys_down);
}

static bool desk_keys_type_w(uint64_t request_id) {
    desk_app_mon_req req = {.kind = DESK_MON_KEY, .button_or_pressed = 1u, .key_or_pad = GUEST_KEY_W,
                            .request_id = request_id};
    return desk_app_enqueue_mon(&keys_kit.app, &req) && desk_kit_run_turns(&keys_kit, 12u, 50u);
}

static bool desk_keys_up_before_w(const char *up_event) {
    size_t w_down = desk_keys_find_from(0u, "{\"type\":\"qcode\",\"data\":\"w\"},\"down\":true");
    size_t key_up = desk_keys_find_from(0u, up_event);
    return w_down != SIZE_MAX && key_up != SIZE_MAX && key_up < w_down;
}

static bool desk_keys_ctrl_up_before_w(void) {
    return desk_keys_up_before_w("{\"type\":\"qcode\",\"data\":\"ctrl\"},\"down\":false");
}

static bool desk_keys_alt_up_before_w(void) {
    return desk_keys_up_before_w("{\"type\":\"qcode\",\"data\":\"alt\"},\"down\":false") &&
           desk_keys_find_from(0u, "\"data\":\"home\"") == SIZE_MAX;
}

static void t_desk_keys_release_a_letter_on_lock(ctest_t *test) {
    CHECK(test, desk_keys_setup_unlocked_qmp());
    CHECK(test, desk_keys_hold(GUEST_KEY_A, 40u));
    keys_kit.lock_file_present = 1u;
    CHECK(test, desk_kit_run_turns(&keys_kit, 4u, 1000u));
    keys_kit.lock_file_present = 0u;
    CHECK(test, desk_kit_run_turns(&keys_kit, 10u, 1000u));
    CHECK(test, !desk_app_keys_any(&keys_kit.app.mon_keys_down));
    CHECK(test, desk_keys_find_from(0u, "{\"type\":\"qcode\",\"data\":\"a\"},\"down\":false") != SIZE_MAX);
}

static void t_desk_keys_a_refused_release_is_tried_again(ctest_t *test) {
    CHECK(test, desk_keys_setup_unlocked_qmp());
    CHECK(test, desk_keys_hold(GUEST_KEY_CTRL, 41u));
    keys_kit.qmp_refuse_ups = 1u;
    desk_app_queue_cancel_monitor(&keys_kit.app);
    CHECK(test, desk_keys_type_w(42u));
    CHECK(test, !desk_app_keys_any(&keys_kit.app.mon_keys_down) ||
                    keys_kit.app.mon_keys_down.words[0] == UINT64_C(1) << (GUEST_KEY_W - 1u));
    CHECK(test, desk_keys_ctrl_up_before_w());
}

static void t_desk_keys_nothing_is_typed_while_a_key_is_stuck(ctest_t *test) {
    CHECK(test, desk_keys_setup_unlocked_qmp());
    CHECK(test, desk_keys_hold(GUEST_KEY_CTRL, 43u));
    keys_kit.qmp_refuse_ups = 1000u;
    desk_app_queue_cancel_monitor(&keys_kit.app);
    CHECK(test, desk_keys_type_w(44u));
    CHECK(test, desk_app_keys_any(&keys_kit.app.mon_keys_down));
    CHECK_EQ_U64(test, desk_keys_find_from(0u, "{\"type\":\"qcode\",\"data\":\"w\"}"), SIZE_MAX);
    keys_kit.qmp_refuse_ups = 0u;
    CHECK(test, desk_keys_type_w(45u));
    CHECK(test, desk_keys_ctrl_up_before_w());
}

static void t_desk_keys_release_on_monitor_down(ctest_t *test) {
    desk_app_mon_req next_req = {.kind = DESK_MON_KEY, .button_or_pressed = 1u, .key_or_pad = GUEST_KEY_ENTER, .request_id = 20u};
    guestmon_down down = {.reason = 1u};
    unsigned char down_raw[sizeof down];
    evhost_delivery down_in = {.system = 0u, .again = false,
                               .head = {.kind = GUEST_GUESTMON_DOWN, .len = sizeof down}};
    memcpy(down_raw, &down, sizeof down);
    down_in.payload = down_raw;
    CHECK(test, desk_keys_setup_unlocked_qmp());
    CHECK(test, desk_keys_press_chord());
    CHECK(test, desk_app_handle_driver(&keys_kit.app, &down_in));
    CHECK(test, keys_kit.app.mon_release_pending != 0u);
    CHECK(test, desk_app_keys_any(&keys_kit.app.mon_keys_down));
    CHECK(test, desk_app_enqueue_mon(&keys_kit.app, &next_req));
    for (uint32_t turn = 0u; turn < 12u; turn++) {
        CHECK(test, desk_app_turn(&keys_kit.app) == DESK_APP_OK);
    }
    CHECK_EQ_U64(test, keys_kit.app.mon_keys_down.words[0], UINT64_C(1) << 48);
    CHECK_EQ_U64(test, keys_kit.app.mon_keys_down.words[1], 0u);
    desk_keys_check_shift_released_before_next(test);
}

static void t_desk_keys_release_on_driver_fail(ctest_t *test) {
    guestmon_failed failed = {.reason = 3u};
    unsigned char fail_raw[sizeof failed];
    evhost_delivery fail_in = {.system = 0u, .again = false,
                               .head = {.kind = GUEST_GUESTMON_FAILED, .len = sizeof failed}};
    memcpy(fail_raw, &failed, sizeof failed);
    fail_in.payload = fail_raw;
    CHECK(test, desk_keys_setup_unlocked_qmp());
    CHECK(test, desk_keys_press_chord());
    CHECK(test, desk_app_handle_driver(&keys_kit.app, &fail_in));
    CHECK(test, keys_kit.app.mon_release_pending != 0u);
    for (uint32_t turn = 0u; turn < 10u; turn++) {
        CHECK(test, desk_app_turn(&keys_kit.app) == DESK_APP_OK);
    }
    CHECK(test, !desk_app_keys_any(&keys_kit.app.mon_keys_down));
}

static void t_desk_keys_alt_goes_up_when_the_run_stops_before_home(ctest_t *test) {
    CHECK(test, desk_keys_setup_unlocked_qmp());
    CHECK(test, desk_keys_hold(GUEST_KEY_ALT, 50u));
    desk_app_queue_cancel_monitor(&keys_kit.app);
    CHECK(test, desk_keys_type_w(51u));
    CHECK(test, desk_keys_alt_up_before_w());
}

static void t_desk_keys_alt_goes_up_when_the_driver_fails_before_home(ctest_t *test) {
    guestmon_failed failed = {.reason = 3u};
    unsigned char fail_raw[sizeof failed];
    evhost_delivery fail_in = {.head = {.kind = GUEST_GUESTMON_FAILED, .len = sizeof failed}};
    memcpy(fail_raw, &failed, sizeof failed);
    fail_in.payload = fail_raw;
    CHECK(test, desk_keys_setup_unlocked_qmp());
    CHECK(test, desk_keys_hold(GUEST_KEY_ALT, 52u));
    CHECK(test, desk_app_handle_driver(&keys_kit.app, &fail_in));
    CHECK(test, desk_keys_type_w(53u));
    CHECK(test, desk_keys_alt_up_before_w());
}

static void t_desk_keys_refused_at_load_for_forbidden_and_unmapped(ctest_t *test) {
    static const char *const bad_pb_keys[10] = {
        "Ctrl+W", "Ctrl+L", "Ctrl+T", "Ctrl+Shift+I", "F12", "Alt+Tab", "Ctrl+A", "Ctrl+C", "Ctrl+V", "Home",
    };
    static const char *const bad_rb_texts[3] = {
        "readback 1112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f30 4 20 0\nstep key 0 0 5 69 0 7 none none end\n",
        "readback 1112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f30 4 20 0\nstep key 0 0 5 0 0 7 none none end\n",
        "readback 1112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f30 4 20 0\nstep key 0 0 5 70 0 7 none none end\n",
    };
    uint8_t digest[32];
    for (uint32_t idx = 0u; idx < 10u; idx++) {
        desk_pb_input pb_in;
        CHECK(test, desk_keys_build_pb(bad_pb_keys[idx]));
        CHECK(test, sha256_of(keys_pb_buf, strlen(keys_pb_buf), digest));
        pb_in = (desk_pb_input){{(const char *)keys_pb_buf, strlen(keys_pb_buf)}, digest, &keys_pb_scratch};
        CHECK(test, !desk_pb_convert_file(&pb_in, &keys_parsed, &keys_err));
    }
    for (uint32_t idx = 0u; idx < 3u; idx++) {
        core_str_t rb_text = core_str_from_cstr(bad_rb_texts[idx]);
        CHECK(test, sha256_of(rb_text.ptr, rb_text.len, digest));
        CHECK(test, !desk_pb_parse_readback_file(rb_text, digest, &keys_parsed, &keys_err));
    }
}

CTEST_SUITE("desk_root_keys",
            {"desk_keys_shift_tab_exact_qmp_order", t_desk_keys_shift_tab_exact_qmp_order},
            {"desk_keys_all_seven_single_keys_exact_qmp", t_desk_keys_all_seven_single_keys_exact_qmp},
            {"desk_keys_release_on_run_stop_before_next", t_desk_keys_release_on_run_stop_before_next},
            {"desk_keys_release_right_alt_on_lock", t_desk_keys_release_right_alt_on_lock},
            {"desk_keys_release_on_lock", t_desk_keys_release_on_lock},
            {"desk_keys_release_a_letter_on_lock", t_desk_keys_release_a_letter_on_lock},
            {"desk_keys_a_refused_release_is_tried_again", t_desk_keys_a_refused_release_is_tried_again},
            {"desk_keys_nothing_is_typed_while_a_key_is_stuck",
             t_desk_keys_nothing_is_typed_while_a_key_is_stuck},
            {"desk_keys_release_on_monitor_down", t_desk_keys_release_on_monitor_down},
            {"desk_keys_release_on_driver_fail", t_desk_keys_release_on_driver_fail},
            {"desk_keys_alt_goes_up_when_the_run_stops_before_home", t_desk_keys_alt_goes_up_when_the_run_stops_before_home},
            {"desk_keys_alt_goes_up_when_the_driver_fails_before_home", t_desk_keys_alt_goes_up_when_the_driver_fails_before_home},
            {"desk_keys_refused_at_load_for_forbidden_and_unmapped",
             t_desk_keys_refused_at_load_for_forbidden_and_unmapped})
