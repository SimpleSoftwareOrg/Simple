#include <string.h>

#include "apps/desk/root/tests/desk_root_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"

static desk_root_kit ctl_kit;
static char ctl_text_buf[4096];
static char ctl_pb_buf[4096];
static char ctl_status_raw[DESK_CTL_STATUS_BUF_MAX];
static desk_ctl_status_io ctl_status_io;
static ports_kfs_dirent_t ctl_spool_ents[16];

static const char desk_ctl_test_pb[] =
    "playbook alpha_post 1 1280 800\nhost site-alpha.test.example\nprecond session_alive\nprecond console_unlocked\n"
    "landmark ready_home\ncontrol title_box 200,150,400,40 none none Title\ncontrol submit_btn 800,600,160,40 none none Publish\n"
    "screen ready_home\ncheck ready_home model 0,0,1280,800 session_alive\nscreen filled_home\n"
    "check filled_home model 0,0,1280,800 screen_matches\nscreen sent_home\ncheck sent_home model 0,0,1280,800 screen_matches\n"
    "step 1 move title_box ready_home 2000\nstep 2 click title_box filled_home 2000\nstep 3 type title filled_home 3000\n"
    "step 4 move submit_btn filled_home 2000\nstep 5 click submit_btn sent_home 4000\n"
    "preview 0,0,1280,800 preview_matches title\ngate 5 submit_btn submit_ready\nreadback sent_home readback_outcome 5000\n";

static const char desk_ctl_test_rb[] =
    "readback 1112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f30 4 20 0\n"
    "step wait 0 0 10 0 0 7 none none sent_home\n";

static const char desk_ctl_test_ok_json[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
    "\"{\\\"status\\\":\\\"ok\\\"}\"}]}}";

static const char desk_ctl_test_job_one[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
    "\"{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"0102030405060708090a0b0c0d0e0f10\\\","
    "\\\"pub_id\\\":\\\"1112131415161718191a1b1c1d1e1f20\\\","
    "\\\"playbook_hash\\\":\\\"1112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f30\\\","
    "\\\"content_hash\\\":\\\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\\\",\\\"lease_seq\\\":21,"
    "\\\"lease_end_utc\\\":1800003600,\\\"site_id\\\":1,\\\"flags\\\":0,\\\"text\\\":\\\"sample venue notice body xyz\\\",\\\"images\\\":[]}\"}]}}";

static const char desk_ctl_test_job_two[] =
    "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
    "\"{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"2122232425262728292a2b2c2d2e2f30\\\","
    "\\\"pub_id\\\":\\\"3132333435363738393a3b3c3d3e3f40\\\","
    "\\\"playbook_hash\\\":\\\"1112131415161718191a1b1c1d1e1f202122232425262728292a2b2c2d2e2f30\\\","
    "\\\"content_hash\\\":\\\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\\\",\\\"lease_seq\\\":22,"
    "\\\"lease_end_utc\\\":1800003600,\\\"site_id\\\":1,\\\"flags\\\":0,\\\"text\\\":\\\"sample second notice body abc\\\",\\\"images\\\":[]}\"}]}}";

static void desk_ctl_test_set_stat(const char *path, desk_ctl_stat_rc res,
                                   uint32_t uid, uint32_t mode) {
    desk_kit_stat_entry *slot = NULL;
    for (uint32_t idx = 0u; idx < DESK_KIT_STAT_MAX; idx++) {
        if (ctl_kit.stat_rows[idx].used != 0u && strcmp(ctl_kit.stat_rows[idx].path, path) == 0) {
            slot = &ctl_kit.stat_rows[idx];
            break;
        }
        if (slot == NULL && ctl_kit.stat_rows[idx].used == 0u) slot = &ctl_kit.stat_rows[idx];
    }
    if (slot == NULL) return;
    slot->used = 1u;
    slot->result = res;
    slot->info.owner_uid = uid;
    slot->info.mode = mode;
    slot->info.mtime_sec++;
    memset(slot->path, 0, sizeof slot->path);
    memcpy(slot->path, path, strlen(path));
}

static bool desk_ctl_test_put_file(simfs_t *sim, const char *name, const char *text) {
    ports_kfs_t port = simfs_port(sim);
    return port.ops->replace(port.ctx, core_str_from_cstr(name), (ports_bytes_t){text, strlen(text)}, 0600u) == PORTS_KFS_OK;
}

static bool desk_ctl_test_hex_of(const char *text, char out_hex[65]) {
    uint8_t digest[32];
    if (!sha256_of(text, strlen(text), digest)) return false;
    desk_ctl_hex_lower(digest, 32u, out_hex);
    out_hex[64] = '\0';
    return true;
}

static void desk_ctl_test_init_paths(void) {
    desk_kit_reset(&ctl_kit, 1800000000);
    ctl_kit.settings.settings_full = core_str_from_cstr("/etc/desk/desk.cfg");
    ctl_kit.settings.settings_dir = core_str_from_cstr("/etc/desk");
    ctl_kit.settings.settings_file = core_str_from_cstr("desk.cfg");
    ctl_kit.settings.status_dir = core_str_from_cstr("/run/desk");
    ctl_kit.settings.status_file = core_str_from_cstr("desk.status");
    ctl_kit.settings.spool_dir = core_str_from_cstr("/var/spool/desk");
    ctl_kit.settings.owner_uid = DESK_KIT_LOCK_UID;
    ctl_kit.settings.has_owner_uid = 1u;
    desk_ctl_test_set_stat("/var/spool/desk", DESK_CTL_STAT_DIR, DESK_KIT_LOCK_UID, 0700u);
}

static bool desk_ctl_test_build_full_cfg(const char *pb_hex, const char *rb_hex,
                                         const char *hours_line, const char *timeout_line) {
    core_buf_t out;
    if (!core_buf_init(&out, ctl_text_buf, sizeof ctl_text_buf)) return false;
    core_buf_put_str(&out, core_str_from_cstr("site 1 site_alpha\nplaybook alpha.pb "));
    core_buf_put_str(&out, core_str_from_cstr(pb_hex));
    core_buf_put_str(&out, core_str_from_cstr("\nreadback alpha.rb "));
    core_buf_put_str(&out, core_str_from_cstr(rb_hex));
    core_buf_put_str(&out, core_str_from_cstr("\n"));
    core_buf_put_str(&out, core_str_from_cstr(hours_line));
    core_buf_put_str(&out, core_str_from_cstr("\nsite_rest 7200 60 120\nstep_classes "));
    core_buf_put_str(&out, core_str_from_cstr(pb_hex));
    core_buf_put_str(&out, core_str_from_cstr(" short,keep,keep,keep,keep\nretention 7200 864000\n"));
    core_buf_put_str(&out, core_str_from_cstr(timeout_line));
    core_buf_put_str(&out, core_str_from_cstr("\nreadback_wait 300\nclub_config club.test.example /mcp DESK_CLUB_TOKEN 60 10 600 8000\n"
                                              "console_settings 15 0\nconsole_landmark 1 "));
    core_buf_put_str(&out, core_str_from_cstr(pb_hex));
    core_buf_put_str(&out, core_str_from_cstr(" 7\ninput_caps 40 6 3\ninput_frame 1280 800\ninput_seed 12345\nscreen_size 1280 800\n"));
    return !core_buf_overflow(&out);
}

static bool desk_ctl_test_write_full_files(const char *pb_hex, const char *rb_hex,
                                           const char *hours_line, const char *timeout_line) {
    if (!desk_ctl_test_build_full_cfg(pb_hex, rb_hex, hours_line, timeout_line)) return false;
    if (!desk_ctl_test_put_file(&ctl_kit.settings_fs, "alpha.pb", desk_ctl_test_pb)) return false;
    if (!desk_ctl_test_put_file(&ctl_kit.settings_fs, "alpha.rb", desk_ctl_test_rb)) return false;
    if (!desk_ctl_test_put_file(&ctl_kit.settings_fs, "desk.cfg", ctl_text_buf)) return false;
    desk_ctl_test_set_stat("/etc/desk/alpha.pb", DESK_CTL_STAT_REGULAR, DESK_KIT_LOCK_UID, 0600u);
    desk_ctl_test_set_stat("/etc/desk/alpha.rb", DESK_CTL_STAT_REGULAR, DESK_KIT_LOCK_UID, 0600u);
    desk_ctl_test_set_stat("/etc/desk/desk.cfg", DESK_CTL_STAT_REGULAR, DESK_KIT_LOCK_UID, 0600u);
    return true;
}

typedef struct desk_ctl_kind_counts {
    uint32_t kind_hits[16];
    uint32_t cleared_hits;
} desk_ctl_kind_counts;

static const uint16_t desk_ctl_tracked_kinds[15] = {
    GUEST_INPUT_CAPS_SET, GUEST_INPUT_SEED_SET, GUEST_INPUT_FRAME_SET,
    GUEST_SCREEN_SIZE_SET, GUEST_CONSOLE_SETTINGS_SET, GUEST_CONSOLE_LANDMARK_SET,
    WORK_PLAYBOOK_LOADED, WORK_READBACK_LOADED, WORK_STEP_CLASSES_SET,
    WORK_RETENTION_SET, WORK_SITE_REST_SET, WORK_SITE_HOURS_SET,
    WORK_READBACK_WAIT_SET, WORK_CLUB_CONFIG_SET, WORK_VERIFY_TIMEOUT_SET,
};

static bool desk_ctl_test_visit_counts(void *context, const rawfile_record *record) {
    desk_ctl_kind_counts *counts = context;
    if (record->type != RAWFILE_EVENT) return true;
    if (record->head.kind == WORK_SITE_CLEARED) counts->cleared_hits++;
    for (uint32_t idx = 0u; idx < 15u; idx++) {
        if (record->head.kind == desk_ctl_tracked_kinds[idx]) counts->kind_hits[idx]++;
    }
    return true;
}

static bool desk_ctl_test_scan_counts(desk_ctl_kind_counts *counts) {
    memset(counts, 0, sizeof *counts);
    return evhost_scan(&ctl_kit.app.host, desk_ctl_test_visit_counts, counts) == EVHOST_OK;
}

static bool desk_ctl_test_open_with_ctl(void) {
    return desk_root_open_app(&ctl_kit.world, &ctl_kit.app, &ctl_kit.memory, &ctl_kit.settings) == DESK_APP_OK &&
           desk_root_open_ctl(&ctl_kit.world, &ctl_kit.app, &ctl_kit.ctl, &ctl_kit.settings) == DESK_APP_OK;
}

static bool desk_ctl_test_turns(uint32_t count, uint64_t step_ms) {
    for (uint32_t idx = 0u; idx < count; idx++) {
        if (step_ms > 0u) simclock_advance(&ctl_kit.clock, step_ms);
        desk_kit_answer_pending(&ctl_kit);
        desk_app_rc turn_rc = desk_root_turn_ctl(&ctl_kit.app, &ctl_kit.ctl);
        if (turn_rc != DESK_APP_OK && turn_rc != DESK_APP_E_LOW_SPACE) return false;
    }
    return true;
}

static bool desk_ctl_test_restart_with_ctl(void) {
    desk_kit_stop(&ctl_kit);
    memset(&ctl_kit.app, 0, sizeof ctl_kit.app);
    return desk_ctl_test_open_with_ctl();
}

static bool desk_ctl_test_read_status(size_t *out_len) {
    ports_kfs_t port = simfs_port(&ctl_kit.status_fs);
    memset(ctl_status_raw, 0, sizeof ctl_status_raw);
    return port.ops->read_all(port.ctx, core_str_from_cstr("desk.status"), (ports_room_t){ctl_status_raw, sizeof ctl_status_raw}, out_len) == PORTS_KFS_OK;
}

static bool desk_ctl_test_all_ones(const desk_ctl_kind_counts *counts) {
    for (uint32_t idx = 0u; idx < 15u; idx++) {
        if (counts->kind_hits[idx] != (desk_ctl_tracked_kinds[idx] == GUEST_INPUT_SEED_SET ? 0u : 1u)) return false;
    }
    return true;
}

static bool desk_ctl_test_delta_hours_timeout(const desk_ctl_kind_counts *before,
                                              const desk_ctl_kind_counts *after) {
    for (uint32_t idx = 0u; idx < 15u; idx++) {
        if (after->kind_hits[idx] - before->kind_hits[idx] != ((idx == 11u || idx == 14u) ? 1u : 0u)) return false;
    }
    return true;
}

static bool desk_ctl_test_open_full_cfg(const char *hours_line, const char *timeout_line) {
    char pb_hex[65];
    char rb_hex[65];
    desk_ctl_test_init_paths();
    return desk_ctl_test_hex_of(desk_ctl_test_pb, pb_hex) && desk_ctl_test_hex_of(desk_ctl_test_rb, rb_hex) &&
           desk_ctl_test_write_full_files(pb_hex, rb_hex, hours_line, timeout_line) &&
           desk_ctl_test_open_with_ctl() && desk_ctl_test_turns(24u, 100u);
}

static void t_desk_ctl_start_loads_all_and_restart_no_dup(ctest_t *test) {
    desk_ctl_kind_counts first = {0}; desk_ctl_kind_counts second = {0};
    CHECK(test, desk_ctl_test_open_full_cfg("site_hours 1 540 1020", "verify_timeout 9"));
    CHECK(test, desk_ctl_test_scan_counts(&first) && desk_ctl_test_all_ones(&first));
    CHECK(test, desk_ctl_test_restart_with_ctl() && desk_ctl_test_turns(24u, 100u));
    CHECK(test, desk_ctl_test_scan_counts(&second) && desk_ctl_test_all_ones(&second));
}

static void t_desk_ctl_changed_file_emits_only_diff(ctest_t *test) {
    char pb_hex[65]; char rb_hex[65];
    desk_ctl_kind_counts before = {0}; desk_ctl_kind_counts after = {0};
    CHECK(test, desk_ctl_test_open_full_cfg("site_hours 1 540 1020", "verify_timeout 9"));
    CHECK(test, desk_ctl_test_scan_counts(&before));
    CHECK(test, desk_ctl_test_hex_of(desk_ctl_test_pb, pb_hex) && desk_ctl_test_hex_of(desk_ctl_test_rb, rb_hex));
    CHECK(test, desk_ctl_test_write_full_files(pb_hex, rb_hex, "site_hours 1 600 1080", "verify_timeout 12"));
    CHECK(test, desk_ctl_test_turns(20u, 200u) && desk_ctl_test_scan_counts(&after));
    CHECK(test, desk_ctl_test_delta_hours_timeout(&before, &after));
}

static bool desk_ctl_test_has_bad_cfg_status(void) {
    size_t st_len = 0u;
    if (!desk_ctl_test_read_status(&st_len)) return false;
    return desk_kit_has_bytes(ctl_status_raw, st_len, "settings_errors=1") &&
           desk_kit_has_bytes(ctl_status_raw, st_len, "settings_error_line=2") &&
           desk_kit_has_bytes(ctl_status_raw, st_len, "settings_error_reason=site_hours_range");
}

static void t_desk_ctl_bad_file_changes_nothing_and_shows_status(ctest_t *test) {
    const site_rest_state *srest;
    CHECK(test, desk_ctl_test_open_full_cfg("site_hours 1 540 1020", "verify_timeout 9"));
    CHECK(test, desk_ctl_test_put_file(&ctl_kit.settings_fs, "desk.cfg",
                                       "verify_timeout 20\nsite_hours 1 2000 100\n"));
    desk_ctl_test_set_stat("/etc/desk/desk.cfg", DESK_CTL_STAT_REGULAR, DESK_KIT_LOCK_UID, 0600u);
    CHECK(test, desk_ctl_test_turns(4u, 1000u));
    srest = desk_app_selector_state(&ctl_kit.app, ctl_kit.app.sel_site_rest, NULL);
    CHECK_EQ_U64(test, site_rest_work_start_min(srest), 540u);
    CHECK_EQ_U64(test, ctl_kit.ctl.settings_errors, 1u);
    CHECK_EQ_U64(test, ctl_kit.ctl.settings_error_line, 2u);
    CHECK(test, desk_ctl_test_has_bad_cfg_status());
}

static bool desk_ctl_test_load_refused(const char *want) {
    uint64_t before = ctl_kit.ctl.settings_errors;
    desk_ctl_settings_load(&ctl_kit.app, &ctl_kit.ctl, true);
    return ctl_kit.ctl.settings_errors == before + 1u && strcmp(ctl_kit.ctl.settings_error_reason, want) == 0;
}

static bool desk_ctl_test_refuse_case(desk_ctl_stat_rc st_rc, uint32_t uid, uint32_t mode, const char *want) {
    desk_ctl_test_set_stat("/etc/desk/desk.cfg", st_rc, uid, mode);
    return desk_ctl_test_load_refused(want);
}

static bool desk_ctl_test_spool_empty(void) {
    uint32_t left = 0u;
    bool more = false;
    ports_kfs_t spool = simfs_port(&ctl_kit.spool_fs);
    return spool.ops->list(spool.ctx, core_str_from_cstr(""), (ports_kfs_page_t){ctl_spool_ents, 8u, &left, &more}) == PORTS_KFS_OK &&
           left == 0u;
}

static bool desk_ctl_test_bad_modes_and_hash(const char *rb_hex) {
    char bad_hex[65];
    memset(bad_hex, 'a', 64u);
    bad_hex[64] = '\0';
    return desk_ctl_test_refuse_case(DESK_CTL_STAT_REGULAR, DESK_KIT_LOCK_UID, 0664u, "settings_writable_by_others") &&
           desk_ctl_test_refuse_case(DESK_CTL_STAT_REGULAR, DESK_KIT_LOCK_UID, 0646u, "settings_writable_by_others") &&
           desk_ctl_test_refuse_case(DESK_CTL_STAT_SYMLINK, DESK_KIT_LOCK_UID, 0600u, "settings_symlink") &&
           desk_ctl_test_write_full_files(bad_hex, rb_hex, "site_hours 1 540 1020", "verify_timeout 9") &&
           desk_ctl_test_load_refused("playbook_hash_mismatch");
}

static bool desk_ctl_test_bad_owner_mode_hash(void) {
    char pb_hex[65];
    char rb_hex[65];
    desk_ctl_test_init_paths();
    if (!desk_ctl_test_hex_of(desk_ctl_test_pb, pb_hex) || !desk_ctl_test_hex_of(desk_ctl_test_rb, rb_hex)) return false;
    if (!desk_ctl_test_write_full_files(pb_hex, rb_hex, "site_hours 1 540 1020", "verify_timeout 9")) return false;
    desk_ctl_test_set_stat("/etc/desk/desk.cfg", DESK_CTL_STAT_REGULAR, 9999u, 0600u);
    return desk_ctl_test_open_with_ctl() && strcmp(ctl_kit.ctl.settings_error_reason, "settings_bad_owner") == 0 &&
           desk_ctl_test_bad_modes_and_hash(rb_hex);
}

static void t_desk_ctl_owner_mode_and_hash_refused(ctest_t *test) {
    desk_ctl_kind_counts counts = {0};
    CHECK(test, desk_ctl_test_bad_owner_mode_hash());
    CHECK(test, desk_ctl_test_turns(8u, 200u));
    CHECK(test, desk_ctl_test_scan_counts(&counts));
    CHECK_EQ_U64(test, counts.kind_hits[6], 0u);
    CHECK_EQ_U64(test, counts.kind_hits[11], 0u);
}

static bool desk_ctl_test_write_cfg_with_kit_pb(void) {
    char pb_hex[65];
    core_buf_t out;
    desk_kit_fill_bytes(ctl_kit.pack_buf, 32u, DESK_KIT_HASH_SEED);
    desk_ctl_hex_lower(ctl_kit.pack_buf, 32u, pb_hex);
    pb_hex[64] = '\0';
    if (!core_buf_init(&out, ctl_pb_buf, sizeof ctl_pb_buf)) return false;
    core_buf_put_str(&out, core_str_from_cstr("site 1 site_alpha\nsite_rest 3600 0 0\n"
                                              "club_config club.test.example /mcp DESK_CLUB_TOKEN 0 5 300 10000\n"
                                              "console_settings 10 0\nconsole_landmark 1 "));
    core_buf_put_str(&out, core_str_from_cstr(pb_hex));
    core_buf_put_str(&out, core_str_from_cstr(" 1\ninput_caps 64 5 2\ninput_frame 1280 800\n"
                                              "input_seed 42\nscreen_size 1280 800\nverify_timeout 3\n"));
    if (core_buf_overflow(&out) || !desk_ctl_test_put_file(&ctl_kit.settings_fs, "desk.cfg", ctl_pb_buf)) return false;
    desk_ctl_test_set_stat("/etc/desk/desk.cfg", DESK_CTL_STAT_REGULAR, DESK_KIT_LOCK_UID, 0600u);
    return true;
}

static void desk_ctl_test_answer_challenge(void) {
    desk_app_verifier_wait wait;
    if (!desk_app_pending_verify(&ctl_kit.app, &wait)) return;
    work_verify_replied reply = {0};
    memcpy(reply.frame_hash, wait.frame_hash, WORK_HASH_BYTES);
    reply.run_id = wait.run_id;
    reply.step_index = wait.step_index;
    reply.question_code = wait.question_code;
    reply.answer_code = WORK_VERIFY_NO;
    reply.question_kind = wait.question_kind;
    (void)desk_app_push_input(&ctl_kit.app, WORK_VERIFY_REPLIED, &reply, sizeof reply);
}

static bool desk_ctl_test_drive_to_stop(void) {
    desk_kit_club_reply job_rep = {HTTPS_ANSWERED, 200u, 1u, 0u, desk_ctl_test_job_one};
    desk_kit_club_reply ack_rep = {HTTPS_ANSWERED, 200u, 1u, 0u, desk_ctl_test_ok_json};
    desk_kit_queue_club(&ctl_kit, &job_rep);
    desk_kit_queue_club(&ctl_kit, &ack_rep);
    for (uint32_t turn = 0u; turn < 200u; turn++) {
        simclock_advance(&ctl_kit.clock, 250u);
        desk_kit_answer_pending(&ctl_kit);
        desk_ctl_test_answer_challenge();
        desk_app_rc turn_rc = desk_root_turn_ctl(&ctl_kit.app, &ctl_kit.ctl);
        if (turn_rc != DESK_APP_OK && turn_rc != DESK_APP_E_LOW_SPACE) return false;
        if (site_rest_open_count(desk_app_selector_state(&ctl_kit.app, ctl_kit.app.sel_site_rest, NULL)) > 0u) {
            return true;
        }
    }
    return false;
}

static void desk_ctl_test_stat_all_spool(uint32_t uid, uint32_t mode) {
    ports_kfs_t spool = simfs_port(&ctl_kit.spool_fs);
    uint32_t count = 0u;
    bool more = false;
    if (spool.ops->list(spool.ctx, core_str_from_cstr(""), (ports_kfs_page_t){ctl_spool_ents, 16u, &count, &more}) != PORTS_KFS_OK) return;
    for (uint32_t idx = 0u; idx < count; idx++) {
        char full[256];
        core_str_t entry = {ctl_spool_ents[idx].name, ctl_spool_ents[idx].name_len};
        if (desk_ctl_join_path(core_str_from_cstr("/var/spool/desk"), entry, full)) desk_ctl_test_set_stat(full, DESK_CTL_STAT_REGULAR, uid, mode);
    }
}

static bool desk_ctl_test_setup_stopped_site(void) {
    desk_ctl_test_init_paths();
    if (!desk_ctl_test_write_cfg_with_kit_pb() || !desk_ctl_test_open_with_ctl()) return false;
    if (!desk_ctl_test_turns(20u, 100u) || !desk_kit_load_playbook_and_rb(&ctl_kit)) return false;
    desk_kit_bring_qmp_up(&ctl_kit);
    ctl_kit.auto_answer_landmark = 1u;
    return desk_ctl_test_drive_to_stop();
}

static bool desk_ctl_test_has_hex64_evidence(size_t st_len) {
    const char *needle = "site.site_alpha.evidence_hash=";
    size_t nlen = strlen(needle);
    for (size_t pos = 0u; pos + nlen + 64u <= st_len; pos++) {
        uint8_t raw[32];
        if (memcmp(ctl_status_raw + pos, needle, nlen) != 0) continue;
        return desk_ctl_parse_hex_bytes((desk_ctl_span){ctl_status_raw + pos + nlen, 64u}, raw, 32u);
    }
    return false;
}

static bool desk_ctl_test_stopped_status_clean(void) {
    size_t st_len = 0u;
    if (!desk_ctl_test_read_status(&st_len)) return false;
    return desk_kit_has_bytes(ctl_status_raw, st_len, "site.site_alpha.stopped=true") &&
           desk_kit_has_bytes(ctl_status_raw, st_len, "site.site_alpha.stop_reason=unexpected_screen") &&
           desk_ctl_test_has_hex64_evidence(st_len) &&
           desk_kit_has_bytes(ctl_status_raw, st_len, "input_events_since_lock=0") &&
           desk_kit_has_bytes(ctl_status_raw, st_len, "capture_events_since_lock=0") &&
           !desk_kit_has_bytes(ctl_status_raw, st_len, "sample venue notice body xyz") &&
           !desk_kit_has_bytes(ctl_status_raw, st_len, "fake-club-secret-token-99") &&
           !desk_kit_has_bytes(ctl_status_raw, st_len, "fake-verifier-secret-key-77") &&
           !desk_kit_has_bytes(ctl_status_raw, st_len, "club.test.example");
}

static bool desk_ctl_test_submit_clear(const char *site, uint32_t uid) {
    if (!desk_ctl_write_clear_req(simfs_port(&ctl_kit.spool_fs), ctl_kit.world.wall,
                                  ctl_kit.world.random, core_str_from_cstr(site))) return false;
    desk_ctl_test_stat_all_spool(uid, 0600u);
    return true;
}

static bool desk_ctl_test_status_has_pair(const char *first, const char *second) {
    size_t st_len = 0u;
    return desk_ctl_test_read_status(&st_len) &&
           desk_kit_has_bytes(ctl_status_raw, st_len, first) && desk_kit_has_bytes(ctl_status_raw, st_len, second);
}

static void t_desk_ctl_stop_status_clear_and_next_job(ctest_t *test) {
    desk_kit_club_reply job2_rep = {HTTPS_ANSWERED, 200u, 1u, 0u, desk_ctl_test_job_two};
    desk_kit_club_reply ack2_rep = {HTTPS_ANSWERED, 200u, 1u, 0u, desk_ctl_test_ok_json};
    CHECK(test, desk_ctl_test_setup_stopped_site());
    CHECK(test, desk_ctl_test_turns(4u, 1000u));
    CHECK(test, desk_ctl_test_stopped_status_clean());
    CHECK(test, desk_ctl_test_submit_clear("site_alpha", DESK_KIT_LOCK_UID));
    desk_kit_queue_club(&ctl_kit, &job2_rep);
    desk_kit_queue_club(&ctl_kit, &ack2_rep);
    CHECK(test, desk_ctl_test_turns(20u, 1000u));
    CHECK_EQ_U64(test, site_rest_open_count(desk_app_selector_state(&ctl_kit.app, ctl_kit.app.sel_site_rest, NULL)), 0u);
    CHECK(test, desk_kit_req_has(&ctl_kit, 2u, "\"action\":\"desk_claim\""));
    CHECK(test, desk_ctl_test_status_has_pair("site.site_alpha.stopped=false", "last_clear_outcome=cleared"));
}

static bool desk_ctl_test_clear_when(int64_t wall_sec, const char *site, const char *reason) {
    simclock_wall_set(&ctl_kit.clock, wall_sec, 0u);
    if (!desk_ctl_test_submit_clear(site, DESK_KIT_LOCK_UID) || !desk_ctl_test_turns(4u, 1000u)) return false;
    return desk_ctl_test_status_has_pair("last_clear_outcome=refused", reason);
}

static void t_desk_ctl_clear_refused_locked_and_not_stopped(ctest_t *test) {
    CHECK(test, desk_ctl_test_setup_stopped_site());
    ctl_kit.lock_file_present = 1u;
    CHECK(test, desk_ctl_test_turns(4u, 1000u));
    CHECK(test, desk_ctl_test_clear_when(1800000010, "site_alpha", "last_clear_reason=console_locked"));
    CHECK_EQ_U64(test, site_rest_open_count(desk_app_selector_state(&ctl_kit.app, ctl_kit.app.sel_site_rest, NULL)), 1u);
    ctl_kit.lock_file_present = 0u;
    CHECK(test, desk_ctl_test_turns(8u, 1000u));
    CHECK(test, desk_ctl_test_submit_clear("site_alpha", DESK_KIT_LOCK_UID));
    CHECK(test, desk_ctl_test_turns(4u, 1000u));
    CHECK(test, desk_ctl_test_clear_when(1800000030, "site_alpha", "last_clear_reason=nothing_open"));
    CHECK(test, desk_ctl_test_clear_when(1800000040, "site_unknown", "last_clear_reason=unknown_site"));
    CHECK(test, desk_ctl_test_spool_empty());
}

static void t_desk_ctl_foreign_spool_ignored_and_crash_once(ctest_t *test) {
    desk_ctl_kind_counts counts = {0};
    CHECK(test, desk_ctl_test_setup_stopped_site());
    CHECK(test, desk_ctl_test_submit_clear("site_alpha", 9999u));
    CHECK(test, desk_ctl_test_turns(4u, 1000u));
    CHECK_EQ_U64(test, ctl_kit.ctl.spool_ignored, 1u);
    CHECK(test, desk_ctl_test_submit_clear("site_alpha", DESK_KIT_LOCK_UID));
    desk_ctl_before_turn(&ctl_kit.app, &ctl_kit.ctl);
    CHECK_EQ_I64(test, desk_app_turn(&ctl_kit.app), DESK_APP_OK);
    CHECK(test, desk_ctl_test_restart_with_ctl());
    CHECK(test, desk_ctl_test_turns(6u, 500u));
    CHECK(test, desk_ctl_test_scan_counts(&counts));
    CHECK_EQ_U64(test, counts.cleared_hits, 1u);
    CHECK(test, desk_ctl_test_spool_empty());
}

static void t_desk_ctl_commands_open_only_their_place_and_stale(ctest_t *test) {
    desk_ctl_test_init_paths();
    CHECK(test, desk_ctl_test_put_file(&ctl_kit.status_fs, "desk.status", "updated_utc=1800000000\nmonitor=up\n"));
    ctl_kit.only_place = DESK_ROOT_PLACE_STATUS;
    ctl_kit.open_place_mask = 0u;
    CHECK_EQ_I64(test, desk_root_cmd_status(&ctl_kit.world, &ctl_kit.settings, &ctl_status_io), 0);
    CHECK_EQ_U64(test, ctl_kit.open_place_mask, 64u);
    CHECK(test, desk_kit_has_bytes(ctl_status_io.out, ctl_status_io.out_len, "worker=running"));
    simclock_wall_set(&ctl_kit.clock, 1800000025, 0u);
    CHECK_EQ_I64(test, desk_root_cmd_status(&ctl_kit.world, &ctl_kit.settings, &ctl_status_io), 1);
    CHECK(test, desk_kit_has_bytes(ctl_status_io.out, ctl_status_io.out_len, "worker=not_running"));
    ctl_kit.settings.clear_site = core_str_from_cstr("site_alpha");
    ctl_kit.only_place = DESK_ROOT_PLACE_SPOOL;
    ctl_kit.open_place_mask = 0u;
    CHECK_EQ_I64(test, desk_root_cmd_clear(&ctl_kit.world, &ctl_kit.settings), 0);
    CHECK_EQ_U64(test, ctl_kit.open_place_mask, 128u);
}

static void t_desk_ctl_status_rate_limited_to_once_per_second(ctest_t *test) {
    desk_ctl_test_init_paths();
    CHECK(test, desk_ctl_test_open_with_ctl());
    CHECK(test, desk_ctl_test_turns(1u, 100u));
    CHECK_EQ_U64(test, ctl_kit.ctl.status_writes, 1u);
    ctl_kit.ctl.status_dirty = 1u;
    CHECK(test, desk_ctl_test_turns(1u, 200u));
    ctl_kit.ctl.status_dirty = 1u;
    CHECK(test, desk_ctl_test_turns(1u, 200u));
    CHECK_EQ_U64(test, ctl_kit.ctl.status_writes, 1u);
    CHECK(test, desk_ctl_test_turns(1u, 700u));
    CHECK_EQ_U64(test, ctl_kit.ctl.status_writes, 2u);
}

CTEST_SUITE("desk_root_ctl",
            {"desk_ctl_start_loads_all_and_restart_no_dup", t_desk_ctl_start_loads_all_and_restart_no_dup},
            {"desk_ctl_changed_file_emits_only_diff", t_desk_ctl_changed_file_emits_only_diff},
            {"desk_ctl_bad_file_changes_nothing_and_shows_status", t_desk_ctl_bad_file_changes_nothing_and_shows_status},
            {"desk_ctl_owner_mode_and_hash_refused", t_desk_ctl_owner_mode_and_hash_refused},
            {"desk_ctl_stop_status_clear_and_next_job", t_desk_ctl_stop_status_clear_and_next_job},
            {"desk_ctl_clear_refused_locked_and_not_stopped", t_desk_ctl_clear_refused_locked_and_not_stopped},
            {"desk_ctl_foreign_spool_ignored_and_crash_once", t_desk_ctl_foreign_spool_ignored_and_crash_once},
            {"desk_ctl_commands_open_only_their_place_and_stale", t_desk_ctl_commands_open_only_their_place_and_stale},
            {"desk_ctl_status_rate_limited_to_once_per_second", t_desk_ctl_status_rate_limited_to_once_per_second})
