#include <string.h>

#include "apps/desk/root/tests/desk_root_kit.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/sim/testfit/testfit.h"

static const char desk_kit_creds_default[] =
    "DESK_CLUB_TOKEN=fake-club-secret-token-99\n"
    "DESK_CLUB_TOKEN_HOSTS=club.test.example\n"
    "DESK_VERIFIER_KEY=fake-verifier-secret-key-77\n";

static const char desk_kit_live_url[] = "https://site.test.example/live/99";

static simfs_t *desk_kit_place_fs(desk_root_kit *kit, uint8_t place) {
    if (place == DESK_ROOT_PLACE_DATA) return &kit->data_fs;
    if (place == DESK_ROOT_PLACE_BLOBS) return &kit->blob_fs;
    if (place == DESK_ROOT_PLACE_SHOTS) return &kit->shots_fs;
    if (place == DESK_ROOT_PLACE_CREDS) return &kit->creds_fs;
    if (place == DESK_ROOT_PLACE_SETTINGS) return &kit->settings_fs;
    if (place == DESK_ROOT_PLACE_STATUS) return &kit->status_fs;
    if (place == DESK_ROOT_PLACE_SPOOL) return &kit->spool_fs;
    if (place == DESK_ROOT_PLACE_MEDIA) return &kit->media_fs;
    return NULL;
}

bool desk_kit_open_place(void *context, uint8_t place, core_str_t path, ports_kfs_t *out_files) {
    desk_root_kit *kit = context;
    simfs_t *sim;
    (void)path;
    if (kit->only_place != 0u && kit->only_place != place) return false;
    sim = place == DESK_ROOT_PLACE_GUEST || place == DESK_ROOT_PLACE_GUEST_CONFIG ? &kit->guest_fs : desk_kit_place_fs(kit, place);
    if (sim == NULL) return false;
    kit->open_place_calls++;
    kit->open_place_mask |= (1u << place);
    *out_files = simfs_port(sim);
    return true;
}

void desk_kit_close_places(void *context) {
    (void)context;
}

static void desk_kit_say(void *context, bool error, core_str_t line) {
    (void)context;
    (void)error;
    (void)line;
}

bool desk_kit_stopping(void *context) {
    (void)context;
    return true;
}

static ports_lock_err_t desk_kit_lock_acq(void *context, core_str_t key, uint64_t deadline_ms) {
    desk_root_kit *kit = context;
    (void)key;
    (void)deadline_ms;
    if (kit->host_lock_held != 0u) return PORTS_LOCK_E_BUSY;
    kit->host_lock_held = 1u;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t desk_kit_lock_rel(void *context) {
    desk_root_kit *kit = context;
    kit->host_lock_held = 0u;
    return PORTS_LOCK_OK;
}

static bool desk_kit_lock_held(void *context) {
    desk_root_kit *kit = context;
    return kit->host_lock_held != 0u;
}

static const ports_lock_ops_t desk_kit_lock_ops = {
    .acquire = desk_kit_lock_acq,
    .release = desk_kit_lock_rel,
    .held = desk_kit_lock_held,
};

static consolelock_stat_rc desk_kit_stat_probe(void *context, const char *path, uint32_t *out_uid) {
    desk_root_kit *kit = context;
    (void)path;
    kit->lock_probe_calls++;
    if (kit->lock_override != CONSOLELOCK_STAT_MISSING) return kit->lock_override;
    if (kit->lock_file_present == 0u) return CONSOLELOCK_STAT_MISSING;
    *out_uid = kit->lock_file_uid;
    return CONSOLELOCK_STAT_REGULAR;
}

static desk_ctl_stat_rc desk_kit_ctl_stat_probe(void *context, const char *path,
                                                desk_ctl_stat_info *out_info) {
    desk_root_kit *kit = context;
    if (path == NULL || out_info == NULL) return DESK_CTL_STAT_IO;
    memset(out_info, 0, sizeof *out_info);
    for (uint32_t idx = 0u; idx < DESK_KIT_STAT_MAX; idx++) {
        if (kit->stat_rows[idx].used != 0u && strcmp(kit->stat_rows[idx].path, path) == 0) {
            *out_info = kit->stat_rows[idx].info;
            return kit->stat_rows[idx].result;
        }
    }
    return DESK_CTL_STAT_MISSING;
}

static const desk_ctl_stat_ops desk_kit_ctl_stat_ops = {.probe = desk_kit_ctl_stat_probe};

static const consolelock_stat_ops desk_kit_stat_ops = {.probe = desk_kit_stat_probe};

static void desk_kit_init_settings(desk_root_kit *kit) {
    desk_root_defaults(&kit->settings);
    kit->settings.data_dir = core_str_from_cstr("data");
    kit->settings.blobs_dir = core_str_from_cstr("blobs");
    kit->settings.shots_dir = core_str_from_cstr("/var/shots");
    kit->settings.media_dir = core_str_from_cstr("media");
    kit->settings.creds_dir = core_str_from_cstr("creds");
    kit->settings.creds_file = core_str_from_cstr("desk.creds");
    kit->settings.socket_path = core_str_from_cstr("qmp.sock");
    kit->settings.lock_path = core_str_from_cstr("console.lock");
    kit->settings.lock_uid = DESK_KIT_LOCK_UID;
    kit->settings.club_host = core_str_from_cstr("club.test.example");
    kit->settings.verifier_timeout_s = 3u;
}

static const desk_root_world_ops desk_kit_world_ops = {.open_place = desk_kit_open_place, .close_places = desk_kit_close_places,
                                                       .say = desk_kit_say, .stopping = desk_kit_stopping};

static const https_transport_ops desk_kit_transport_ops = {.exchange = desk_kit_https_exchange};

static void desk_kit_bind_world(desk_root_kit *kit) {
    kit->world = (desk_root_world){
        .context = kit,
        .ops = &desk_kit_world_ops,
        .shots_reader = simforeign_port(&kit->shots_folder),
        .lock = {.ops = &desk_kit_lock_ops, .ctx = kit},
        .lock_key = core_str_from_cstr("events.raw.lock"),
        .mono = simclock_port(&kit->clock),
        .wall = simclock_wall_port(&kit->clock),
        .random = simrng_port(&kit->rng),
        .qmp = {.ops = &desk_kit_qmp_ops, .context = kit},
        .console_stat = {.ops = &desk_kit_stat_ops, .context = kit},
        .ctl_stat = {.ops = &desk_kit_ctl_stat_ops, .context = kit},
        .transport = {.context = kit, .ops = &desk_kit_transport_ops},
        .sink = {.context = kit, .say = desk_kit_say},
    };
}

static void desk_kit_reset_fs(desk_root_kit *kit) {
    testfit_sure(simfs_init(&kit->data_fs, (simfs_storage){kit->data_mem, sizeof kit->data_mem}, 16u, DESK_KIT_DATA_BYTES));
    testfit_sure(simfs_init(&kit->blob_fs, (simfs_storage){kit->blob_mem, sizeof kit->blob_mem}, 64u, DESK_KIT_BLOB_BYTES));
    testfit_sure(simfs_init(&kit->shots_fs, (simfs_storage){kit->shots_mem, sizeof kit->shots_mem}, 16u, DESK_KIT_SHOTS_BYTES));
    kit->shots_folder = (simforeign){.files = simfs_port(&kit->shots_fs)};
    testfit_sure(simfs_init(&kit->creds_fs, (simfs_storage){kit->creds_mem, sizeof kit->creds_mem}, 4u, DESK_KIT_CREDS_BYTES));
    testfit_sure(simfs_init(&kit->settings_fs, (simfs_storage){kit->settings_mem, sizeof kit->settings_mem}, 8u, DESK_KIT_SETTINGS_BYTES));
    testfit_sure(simfs_init(&kit->status_fs, (simfs_storage){kit->status_mem, sizeof kit->status_mem}, 4u, DESK_KIT_STATUS_BYTES));
    testfit_sure(simfs_init(&kit->spool_fs, (simfs_storage){kit->spool_mem, sizeof kit->spool_mem}, 16u, DESK_KIT_SPOOL_BYTES));
    testfit_sure(simfs_init(&kit->media_fs, (simfs_storage){kit->media_mem, sizeof kit->media_mem}, 16u, DESK_KIT_MEDIA_BYTES));
    testfit_sure(simfs_init(&kit->guest_fs, (simfs_storage){kit->guest_mem, sizeof kit->guest_mem}, 4u, DESK_KIT_GUEST_BYTES));
}

void desk_kit_reset(desk_root_kit *kit, int64_t wall_utc_sec) {
    qmpsim_config qcfg;
    memset(kit, 0, sizeof *kit);
    desk_kit_reset_fs(kit);
    kit->stat_default_uid = DESK_KIT_LOCK_UID;
    kit->stat_default_mode = 0600u;
    simclock_init(&kit->clock, 5000u);
    simclock_wall_set(&kit->clock, wall_utc_sec, 0u);
    simrng_seed(&kit->rng, 42u);
    memset(&qcfg, 0, sizeof qcfg);
    qcfg.record_buf = kit->qmp_record;
    qcfg.record_cap = sizeof kit->qmp_record;
    testfit_sure(qmpsim_init(&kit->qmp, &qcfg));
    kit->lock_file_uid = DESK_KIT_LOCK_UID;
    kit->lock_override = CONSOLELOCK_STAT_MISSING;
    desk_kit_init_settings(kit);
    desk_kit_bind_world(kit);
    testfit_sure(desk_kit_write_creds(kit, desk_kit_creds_default));
}

bool desk_kit_write_creds(desk_root_kit *kit, const char *text) {
    ports_kfs_t creds = simfs_port(&kit->creds_fs);
    return creds.ops->replace(creds.ctx, core_str_from_cstr("desk.creds"), (ports_bytes_t){text, strlen(text)}, 0400u) == PORTS_KFS_OK;
}

bool desk_kit_start(desk_root_kit *kit) {
    return desk_root_open_app(&kit->world, &kit->app, &kit->memory, &kit->settings) == DESK_APP_OK;
}

void desk_kit_stop(desk_root_kit *kit) {
    desk_app_stop(&kit->app);
    kit->host_lock_held = 0u;
}

bool desk_kit_restart(desk_root_kit *kit) {
    desk_kit_stop(kit);
    memset(&kit->app, 0, sizeof kit->app);
    kit->qmp_send_seen = 0u;
    kit->qmp_recv_seen = 0u;
    return desk_kit_start(kit);
}

void desk_kit_bring_qmp_up(desk_root_kit *kit) {
    testfit_sure(desk_app_turn(&kit->app) == DESK_APP_OK);
    testfit_sure(desk_app_turn(&kit->app) == DESK_APP_OK);
}

bool desk_kit_finish_start(desk_root_kit *kit) {
    for (uint32_t turn = 0u; turn < DESK_KIT_START_TURNS && kit->app.mon_start_release != 0u; turn++) {
        if (!desk_kit_run_turns(kit, 1u, 100u)) return false;
    }
    return kit->app.mon_start_release == 0u;
}

uint32_t desk_kit_count_target_moves(const desk_root_kit *kit) {
    return desk_kit_count_qmp_substr(kit, "\"axis\":\"x\"") -
           desk_kit_count_qmp_substr(kit, "\"axis\":\"x\",\"value\":32511}");
}

void desk_kit_queue_club_bytes(desk_root_kit *kit, const desk_kit_club_reply *reply, uint32_t body_len) {
    uint32_t slot;
    if (kit->club_reply_count >= DESK_KIT_CLUB_REQS_MAX) return;
    slot = (kit->club_reply_head + kit->club_reply_count) % DESK_KIT_CLUB_REQS_MAX;
    kit->club_replies[slot] = *reply;
    kit->club_reply_lens[slot] = body_len;
    kit->club_reply_count++;
}

void desk_kit_queue_club(desk_root_kit *kit, const desk_kit_club_reply *reply) {
    desk_kit_queue_club_bytes(kit, reply, 0u);
}

void desk_kit_fill_bytes(uint8_t *dst, uint32_t count, uint8_t seed) {
    for (uint32_t idx = 0u; idx < count; idx++) dst[idx] = desk_kit_u8_of(seed + idx);
}

static void desk_kit_init_step(work_step *step, uint8_t kind, const char *text_ref, uint8_t flags) {
    memset(step, 0, sizeof *step);
    step->kind = kind;
    step->flags = flags;
    step->cap_ticks = 30u;
    step->pos_x = 920u;
    step->pos_y = 660u;
    if (text_ref != NULL) {
        size_t len = strlen(text_ref);
        if (len >= WORK_NAME_BYTES) len = WORK_NAME_BYTES - 1u;
        memcpy(step->text_ref, text_ref, len);
    }
}

static work_step desk_kit_pb_steps[7];

static bool desk_kit_load_readback(desk_root_kit *kit) {
    work_step rb_step;
    work_readback_loaded readback = {0};
    uint32_t bytes;
    desk_kit_init_step(&rb_step, WORK_STEP_WAIT, NULL, 0u);
    desk_kit_fill_bytes(readback.playbook_hash, WORK_HASH_BYTES, DESK_KIT_HASH_SEED);
    readback.max_tries = 3u;
    readback.spacing_ticks = 10u;
    readback.step_count = 1u;
    bytes = verify_pack_readback(&readback, &rb_step, kit->pack_buf, sizeof kit->pack_buf);
    return bytes != 0u && desk_app_push_input(&kit->app, WORK_READBACK_LOADED, kit->pack_buf, bytes) == DESK_APP_OK;
}

bool desk_kit_load_custom_playbook(desk_root_kit *kit, const work_step *steps, uint16_t count, uint16_t gate_step) {
    work_playbook_loaded playbook = {0};
    uint32_t bytes;
    desk_kit_fill_bytes(playbook.playbook_hash, WORK_HASH_BYTES, DESK_KIT_HASH_SEED);
    playbook.wait_budget_ticks = 300u;
    playbook.step_cap = 16u;
    playbook.step_count = count;
    playbook.gate_step = gate_step;
    bytes = run_pack_playbook(&playbook, steps, kit->pack_buf, sizeof kit->pack_buf);
    return bytes != 0u && desk_app_push_input(&kit->app, WORK_PLAYBOOK_LOADED, kit->pack_buf, bytes) == DESK_APP_OK;
}

bool desk_kit_load_playbook_and_rb(desk_root_kit *kit) {
    desk_kit_init_step(&desk_kit_pb_steps[0], WORK_STEP_TYPE, "title", 0u);
    desk_kit_init_step(&desk_kit_pb_steps[1], WORK_STEP_TYPE, "event_date", 0u);
    desk_kit_init_step(&desk_kit_pb_steps[2], WORK_STEP_TYPE, "body_text", 0u);
    desk_kit_init_step(&desk_kit_pb_steps[3], WORK_STEP_UPLOAD, "image_1", 0u);
    desk_kit_init_step(&desk_kit_pb_steps[4], WORK_STEP_WAIT, NULL, WORK_STEP_FLAG_PREVIEW);
    desk_kit_init_step(&desk_kit_pb_steps[5], WORK_STEP_MOVE, NULL, 0u);
    desk_kit_init_step(&desk_kit_pb_steps[6], WORK_STEP_CLICK, NULL, WORK_STEP_FLAG_SUBMIT);
    if (!desk_kit_load_custom_playbook(kit, desk_kit_pb_steps, 7u, 6u)) {
        return false;
    }
    return desk_kit_load_readback(kit);
}

static bool desk_kit_cfg_guest(desk_root_kit *kit) {
    guest_input_seed_set seed = {.seed = 42u};
    guest_input_caps_set caps = {.actions_per_run = 64u, .runs_per_day = 5u, .submits_per_site_per_day = 2u};
    guest_console_settings_set cset = {.probe_limit_ticks = 10u, .rest_ticks = 0u};
    guest_console_landmark_set lset = {.landmark_code = 1u, .site_id = DESK_KIT_SITE_ID};
    desk_kit_fill_bytes(lset.playbook_hash, EV_BLOB_HASH_BYTES, DESK_KIT_HASH_SEED);
    if (desk_app_push_input(&kit->app, GUEST_CONSOLE_SETTINGS_SET, &cset, sizeof cset) != DESK_APP_OK) return false;
    if (desk_app_turn(&kit->app) != DESK_APP_OK) return false;
    if (desk_app_push_input(&kit->app, GUEST_CONSOLE_LANDMARK_SET, &lset, sizeof lset) != DESK_APP_OK) return false;
    if (desk_app_push_input(&kit->app, GUEST_INPUT_SEED_SET, &seed, sizeof seed) != DESK_APP_OK) return false;
    if (desk_app_push_input(&kit->app, GUEST_INPUT_CAPS_SET, &caps, sizeof caps) != DESK_APP_OK) return false;
    return desk_app_turn(&kit->app) == DESK_APP_OK;
}

bool desk_kit_configure_desk(desk_root_kit *kit) {
    work_site_rest_set rest = {.warning_rest_s = 3600u, .other_rest_s = 0u, .run_gap_s = 0u};
    if (!desk_kit_cfg_guest(kit)) return false;
    if (desk_app_push_input(&kit->app, WORK_SITE_REST_SET, &rest, sizeof rest) != DESK_APP_OK) return false;
    if (!desk_kit_load_playbook_and_rb(kit)) return false;
    return desk_app_turn(&kit->app) == DESK_APP_OK;
}

static void desk_kit_answer(desk_root_kit *kit, uint16_t kind, const void *payload, uint32_t len) {
    desk_app_rc pushed = desk_app_push_input(&kit->app, kind, payload, len);
    testfit_sure(pushed == DESK_APP_OK || pushed == DESK_APP_E_FULL);
}

static void desk_kit_answer_verify_item(desk_root_kit *kit, const desk_app_verifier_wait *wait, uint8_t ans) {
    work_verify_replied reply = {0};
    memcpy(reply.frame_hash, wait->frame_hash, WORK_HASH_BYTES);
    reply.run_id = wait->run_id;
    reply.step_index = wait->step_index;
    reply.question_code = wait->question_code;
    reply.answer_code = ans;
    reply.question_kind = wait->question_kind;
    kit->verifier_calls++;
    desk_kit_answer(kit, WORK_VERIFY_REPLIED, &reply, sizeof reply);
}

static void desk_kit_maybe_push_rb_addr(desk_root_kit *kit, uint32_t run_id) {
    work_readback_address addr = {.run_id = run_id, .step_index = 0u};
    size_t len = strlen(desk_kit_live_url);
    uint32_t head_len = sizeof addr;
    if (kit->rb_sent != 0u || kit->auto_rb_live == 0u) return;
    addr.url_bytes = desk_kit_u16_of(len);
    memcpy(kit->pack_buf, &addr, head_len);
    memcpy(kit->pack_buf + head_len, desk_kit_live_url, len);
    if (desk_app_push_input(&kit->app, WORK_READBACK_ADDRESS, kit->pack_buf,
                            head_len + addr.url_bytes) == DESK_APP_OK) {
        kit->rb_sent = 1u;
    }
}

static void desk_kit_answer_verify(desk_root_kit *kit, const desk_app_verifier_wait *wait) {
    if (wait->question_kind == WORK_QKIND_READBACK && kit->auto_answer_readback != 0u) {
        desk_kit_maybe_push_rb_addr(kit, wait->run_id);
        desk_kit_answer_verify_item(kit, wait, kit->auto_rb_live != 0u ? WORK_VERIFY_PRESENT : WORK_VERIFY_ABSENT);
    } else if (wait->question_kind == WORK_QKIND_STEP && kit->auto_answer_verifier != 0u) {
        desk_kit_answer_verify_item(kit, wait, WORK_VERIFY_YES);
    }
}

void desk_kit_answer_pending(desk_root_kit *kit) {
    guest_console_landmark_wanted wanted;
    desk_app_verifier_wait wait;
    if (kit->auto_answer_landmark != 0u && desk_app_pending_landmark(&kit->app, &wanted)) {
        guest_console_landmark_checked checked = {
            .check_id = wanted.check_id, .site_id = wanted.site_id, .passed = GUEST_LANDMARK_PASSED};
        kit->verifier_calls++;
        desk_kit_answer(kit, GUEST_CONSOLE_LANDMARK_CHECKED, &checked, sizeof checked);
    }
    if (kit->auto_answer_preview != 0u && desk_app_pending_preview(&kit->app, &wait)) {
        desk_kit_answer_verify_item(kit, &wait, kit->auto_preview_no != 0u ? WORK_VERIFY_NO : WORK_VERIFY_YES);
    }
    if (desk_app_pending_verify(&kit->app, &wait)) desk_kit_answer_verify(kit, &wait);
    uint32_t word = desk_app_word_waiting(&kit->app);
    if (kit->word_silent == 0u && word != 0u) testfit_sure(desk_app_word_answer(&kit->app, word, kit->word_no == 0u));
}

bool desk_kit_run_turns(desk_root_kit *kit, uint32_t turns, uint64_t step_ms) {
    for (uint32_t idx = 0u; idx < turns; idx++) {
        if (step_ms > 0u) simclock_advance(&kit->clock, step_ms);
        desk_kit_answer_pending(kit);
        desk_app_rc rc_val = desk_app_turn(&kit->app);
        if (rc_val != DESK_APP_OK && rc_val != DESK_APP_E_LOW_SPACE) return false;
    }
    return true;
}

bool desk_kit_has_raw(const void *hay, size_t hay_len, const void *needle, size_t nlen) {
    const unsigned char *bytes = hay;
    if (needle == NULL || nlen == 0u || hay_len < nlen) return false;
    for (size_t pos = 0u; pos + nlen <= hay_len; pos++) {
        if (memcmp(bytes + pos, needle, nlen) == 0) return true;
    }
    return false;
}

bool desk_kit_has_bytes(const void *hay, size_t hay_len, const char *needle) {
    return needle != NULL && desk_kit_has_raw(hay, hay_len, needle, strlen(needle));
}

bool desk_kit_scan_events_raw(desk_root_kit *kit, const void *needle, size_t nlen) {
    size_t got = 0u;
    simfs_read read = {kit->scan_buf, sizeof kit->scan_buf, &got};
    if (simfs_read_all(&kit->data_fs, core_str_from_cstr("events.raw"), &read) != PORTS_KFS_OK) {
        return true;
    }
    return desk_kit_has_raw(kit->scan_buf, got, needle, nlen);
}

bool desk_kit_scan_events_for(desk_root_kit *kit, const char *needle) {
    return needle != NULL && desk_kit_scan_events_raw(kit, needle, strlen(needle));
}

bool desk_kit_req_has(const desk_root_kit *kit, uint32_t idx, const char *needle) {
    if (idx >= kit->club_req_count || idx >= DESK_KIT_CLUB_REQS_MAX) return false;
    return desk_kit_has_bytes(kit->club_reqs[idx].body, kit->club_reqs[idx].body_len, needle);
}

bool desk_kit_req_has_mcp_headers(const desk_root_kit *kit, uint32_t idx) {
    const desk_kit_club_req *req;
    if (idx >= kit->club_req_count || idx >= DESK_KIT_CLUB_REQS_MAX) return false;
    req = &kit->club_reqs[idx];
    if (req->header_count != 3u) return false;
    return strcmp(req->header_names[0], "MCP-Protocol-Version") == 0 &&
           strcmp(req->header_values[0], "2026-07-28") == 0 &&
           strcmp(req->header_names[1], "Mcp-Method") == 0 &&
           strcmp(req->header_values[1], "tools/call") == 0 &&
           strcmp(req->header_names[2], "Mcp-Name") == 0 &&
           strcmp(req->header_values[2], "posting") == 0;
}

uint32_t desk_kit_count_qmp_substr(const desk_root_kit *kit, const char *needle) {
    core_str_t rec = qmpsim_recorded(&kit->qmp);
    size_t nlen = strlen(needle);
    uint32_t found = 0u;
    if (nlen == 0u || rec.len < nlen) return 0u;
    for (size_t pos = 0u; pos + nlen <= rec.len; pos++) {
        if (memcmp(rec.ptr + pos, needle, nlen) == 0) found++;
    }
    return found;
}

static ports_kfs_dirent_t desk_kit_blob_entries[64];

uint32_t desk_kit_count_blobs(desk_root_kit *kit) {
    ports_kfs_t blobs = simfs_port(&kit->blob_fs);
    uint32_t count = 0u;
    bool more = false;
    if (blobs.ops->list(blobs.ctx, core_str_from_cstr(""), (ports_kfs_page_t){desk_kit_blob_entries, 64u, &count, &more}) != PORTS_KFS_OK) {
        return 0u;
    }
    return count;
}

uint32_t desk_kit_count_media(desk_root_kit *kit) {
    ports_kfs_t media = simfs_port(&kit->media_fs);
    uint32_t count = 0u;
    bool more = false;
    if (media.ops->list(media.ctx, core_str_from_cstr(""), (ports_kfs_page_t){desk_kit_blob_entries, 64u, &count, &more}) != PORTS_KFS_OK) {
        return 0u;
    }
    return count;
}

static unsigned char desk_kit_media_buf[1024];

bool desk_kit_has_media_file(desk_root_kit *kit, const char *name, const void *expected, size_t len) {
    size_t got = 0u;
    simfs_read read = {desk_kit_media_buf, sizeof desk_kit_media_buf, &got};
    if (len > sizeof desk_kit_media_buf) return false;
    if (simfs_read_all(&kit->media_fs, core_str_from_cstr(name), &read) != PORTS_KFS_OK) return false;
    return got == len && memcmp(desk_kit_media_buf, expected, len) == 0;
}

static bool desk_kit_sel_eq(desk_root_kit *kit, const char *name, uint16_t live_sel) {
    uint32_t live_bytes = 0u;
    uint32_t rep_bytes = 0u;
    uint16_t rep_sel = evreplay_selector(&kit->replay_mem.engine, DESK_APP_SYSTEM, name);
    const void *live = desk_app_selector_state(&kit->app, live_sel, &live_bytes);
    const void *rep = evreplay_state(&kit->replay_mem.engine, DESK_APP_SYSTEM, rep_sel, &rep_bytes);
    return live != NULL && rep != NULL && live_bytes == rep_bytes && memcmp(live, rep, live_bytes) == 0;
}

static bool desk_kit_sels_match(desk_root_kit *kit) {
    return desk_kit_sel_eq(kit, "work.run", kit->app.sel_run) &&
           desk_kit_sel_eq(kit, "work.verify", kit->app.sel_verify) &&
           desk_kit_sel_eq(kit, "work.evidence", kit->app.sel_evidence) &&
           desk_kit_sel_eq(kit, "work.site_rest", kit->app.sel_site_rest) &&
           desk_kit_sel_eq(kit, "work.club_calls", kit->app.sel_club_calls) &&
           desk_kit_sel_eq(kit, "work.content_bind", kit->app.sel_content_bind) &&
           desk_kit_sel_eq(kit, "guest.screen", kit->app.sel_screen) &&
           desk_kit_sel_eq(kit, "guest.guest_gate", kit->app.sel_gate) &&
           desk_kit_sel_eq(kit, "guest.console_lock", kit->app.sel_console);
}

bool desk_kit_replay_matches_live(desk_root_kit *kit) {
    evreplay_report report;
    uint32_t qmp_before = kit->qmp_send_seen + kit->qmp_recv_seen;
    uint32_t club_before = kit->club_req_count;
    uint32_t probe_before = kit->lock_probe_calls;
    if (desk_app_replay(simfs_port(&kit->data_fs), core_str_from_cstr("events.raw"),
                        &kit->replay_mem, &report) != EVREPLAY_SAME) return false;
    if (kit->qmp_send_seen + kit->qmp_recv_seen != qmp_before) return false;
    if (kit->club_req_count != club_before || kit->lock_probe_calls != probe_before) return false;
    return desk_kit_sels_match(kit);
}
