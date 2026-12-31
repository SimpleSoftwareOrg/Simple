#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "tools/e2e/desk/src/scene_internal.h"

bool desk_scene_turn(desk_scene *scene, uint32_t step_ms) {
    desk_app_rc result;
    if (step_ms > 0u) simclock_advance(&scene->clock, (uint64_t)step_ms);
    if (!desk_scene_answer_pending(scene)) return false;
    (void)desk_app_word_answer(&scene->app, desk_app_word_waiting(&scene->app), true);
    result = desk_root_turn_ctl(&scene->app, &scene->ctl);
    return result == DESK_APP_OK || result == DESK_APP_E_LOW_SPACE;
}

bool desk_scene_advance(desk_scene *scene, uint32_t turns) {
    for (uint32_t idx = 0u; idx < turns; idx++) {
        if (!desk_scene_turn(scene, DESK_SCENE_STEP_MS)) return false;
    }
    return true;
}

bool desk_scene_report_acked(const desk_scene *scene) {
    uint32_t bytes = 0u;
    const club_calls_state *club = desk_scene_selector(scene, scene->app.sel_club_calls, &bytes);
    const club_calls_counters *counters = club_calls_get_counters(club);
    return counters != NULL && counters->reports_acked >= 1u;
}

uint32_t desk_scene_qmp_length(const desk_scene *scene) {
    return desk_scene_u32_of(qmpsim_recorded(&scene->qmp).len);
}

core_str_t desk_scene_qmp_text(const desk_scene *scene) {
    return qmpsim_recorded(&scene->qmp);
}

uint32_t desk_scene_qmp_count(const desk_scene *scene, const char *needle) {
    core_str_t record = qmpsim_recorded(&scene->qmp);
    size_t length = strlen(needle);
    uint32_t found = 0u;
    if (length == 0u || record.len < length) return 0u;
    for (size_t pos = 0u; pos + length <= record.len; pos++) {
        if (memcmp(record.ptr + pos, needle, length) == 0) found++;
    }
    return found;
}

bool desk_scene_submit_click_sent(const desk_scene *scene) {
    return desk_scene_qmp_count(scene, "\"button\":\"left\",\"down\":false") >= 4u + DESK_SCENE_START_UPS;
}

static bool desk_scene_kill_due(const desk_scene *scene, uint32_t case_id) {
    if (case_id != DESK_SCENE_CASE_KILL_AFTER_SUBMIT || scene->restarted != 0u) return false;
    if (!desk_scene_submit_click_sent(scene)) return false;
    return scene->report_requests == 0u;
}

static bool desk_scene_run_prefixed(desk_scene *scene, uint32_t seed, uint32_t case_id, bool *out_handled) {
    *out_handled = true;
    if (case_id == DESK_SCENE_CASE_LOCAL_CROP_MISSING) return desk_scene_run_refusal(scene, seed);
    if (case_id == DESK_SCENE_CASE_CONSOLE_THEN_LANDMARK) return desk_scene_run_console_yes(scene, seed);
    if (case_id == DESK_SCENE_CASE_CONSOLE_THEN_LANDMARK_NO) return desk_scene_run_console_no(scene, seed);
    *out_handled = false;
    return true;
}

bool desk_scene_run(desk_scene *scene, uint32_t seed, uint32_t case_id) {
    bool handled = false;
    if (!desk_scene_run_prefixed(scene, seed, case_id, &handled)) return false;
    if (handled) return true;
    if (!desk_scene_open_scene(scene, seed, case_id)) return false;
    if (!desk_scene_settle_initial(scene)) return false;
    for (uint32_t turn = 0u; turn < DESK_SCENE_MAX_TURNS; turn++) {
        if (desk_scene_kill_due(scene, case_id)) {
            if (!desk_scene_restart_app(scene)) return false;
            continue;
        }
        if (!desk_scene_turn(scene, DESK_SCENE_STEP_MS)) return false;
        if (desk_scene_report_acked(scene)) return true;
    }
    return false;
}

bool desk_scene_key_run(const desk_scene *scene, uint32_t run_index, core_buf_t *out) {
    return desk_scene_extract_key_run(qmpsim_recorded(&scene->qmp), run_index, out);
}

uint32_t desk_scene_club_request_count(const desk_scene *scene) {
    return scene->club_req_count;
}

uint32_t desk_scene_club_contains_count(const desk_scene *scene, const char *needle) {
    uint32_t found = 0u;
    uint32_t count = scene->club_req_count < DESK_SCENE_CLUB_REQS_MAX ?
                     scene->club_req_count : DESK_SCENE_CLUB_REQS_MAX;
    for (uint32_t idx = 0u; idx < count; idx++) {
        if (desk_scene_has_text(scene->club_reqs[idx].body, scene->club_reqs[idx].body_len, needle)) found++;
    }
    return found;
}

bool desk_scene_club_request_has(const desk_scene *scene, uint32_t index, const char *needle) {
    if (index >= scene->club_req_count || index >= DESK_SCENE_CLUB_REQS_MAX) return false;
    return desk_scene_has_text(scene->club_reqs[index].body, scene->club_reqs[index].body_len, needle);
}

bool desk_scene_club_request_has_mcp_headers(const desk_scene *scene, uint32_t index) {
    const desk_scene_club_req *req;
    if (scene == NULL || index >= scene->club_req_count || index >= DESK_SCENE_CLUB_REQS_MAX) return false;
    req = &scene->club_reqs[index];
    if (req->header_count != 3u) return false;
    return strcmp(req->header_names[0], "MCP-Protocol-Version") == 0 &&
           strcmp(req->header_values[0], "2026-07-28") == 0 &&
           strcmp(req->header_names[1], "Mcp-Method") == 0 &&
           strcmp(req->header_values[1], "tools/call") == 0 &&
           strcmp(req->header_names[2], "Mcp-Name") == 0 &&
           strcmp(req->header_values[2], "posting") == 0;
}

bool desk_scene_events_has(desk_scene *scene, const char *needle) {
    size_t got = 0u;
    simfs_read read = {scene->scan_buf, sizeof scene->scan_buf, &got};
    if (simfs_read_all(&scene->data_fs, core_str_from_cstr("events.raw"), &read) != PORTS_KFS_OK) {
        return false;
    }
    return desk_scene_has_text(scene->scan_buf, got, needle);
}

uint32_t desk_scene_report_count(const desk_scene *scene) {
    return scene->report_requests;
}

const char *desk_scene_report_result(const desk_scene *scene) {
    return scene->report_result;
}

const char *desk_scene_report_reason(const desk_scene *scene) {
    return scene->report_reason;
}

const char *desk_scene_report_url(const desk_scene *scene) {
    return scene->report_url;
}

uint8_t desk_scene_report_submitted(const desk_scene *scene) {
    return scene->report_submitted;
}

uint8_t desk_scene_report_stop_reason(const desk_scene *scene) {
    return scene->report_stop_reason;
}

static const run_state *desk_scene_run_get(const desk_scene *scene) {
    return desk_scene_selector(scene, scene->app.sel_run, NULL);
}

uint8_t desk_scene_run_result(const desk_scene *scene) {
    return run_last_result(desk_scene_run_get(scene));
}

uint8_t desk_scene_run_stop_reason(const desk_scene *scene) {
    return run_last_stop_reason(desk_scene_run_get(scene));
}

uint8_t desk_scene_run_next_action(const desk_scene *scene) {
    return run_last_next_action(desk_scene_run_get(scene));
}

uint32_t desk_scene_run_steps_taken(const desk_scene *scene) {
    return run_steps_taken(desk_scene_run_get(scene));
}

bool desk_scene_preview_matched(const desk_scene *scene) {
    const verify_state *verify = desk_scene_selector(scene, scene->app.sel_verify, NULL);
    if (verify == NULL || verify_preview_state(verify) != VERIFY_PV_PASSED) return false;
    for (uint16_t idx = 0u; idx < scene->preview_field_count && idx < 4u; idx++) {
        if (verify_preview_field_result(verify, scene->preview_fields[idx].field_code) != WORK_VERIFY_YES) return false;
    }
    return true;
}

bool desk_scene_gate_opened(const desk_scene *scene) {
    const verify_state *verify = desk_scene_selector(scene, scene->app.sel_verify, NULL);
    return verify != NULL && verify_gate_opened_once(verify);
}

static void desk_scene_site_open_state(desk_scene *scene, const uint8_t site_key[WORK_HASH_BYTES],
                                       const site_rest_state *state, desk_scene_site_snapshot *out) {
    uint32_t open_count = site_rest_list_open(state, scene->ctl.open_items, SITE_REST_MAX_ITEMS);
    for (uint32_t idx = 0u; idx < open_count; idx++) {
        if (memcmp(scene->ctl.open_items[idx].site_key, site_key, WORK_HASH_BYTES) == 0) {
            out->stopped = 1u;
            out->stop_reason = scene->ctl.open_items[idx].stop_reason;
            break;
        }
    }
}

bool desk_scene_site_state(desk_scene *scene, desk_scene_site_snapshot *out) {
    uint8_t site_key[WORK_HASH_BYTES];
    uint32_t bytes = 0u;
    int64_t now_us = 0;
    site_rest_site_info info = {0};
    const site_rest_state *state = desk_scene_selector(scene, scene->app.sel_site_rest, &bytes);
    if (state == NULL || out == NULL || !desk_scene_now_us(scene, &now_us)) return false;
    memset(out, 0, sizeof *out);
    site_rest_site_key(DESK_SCENE_SITE_ID, site_key);
    desk_scene_site_open_state(scene, site_key, state, out);
    if (site_rest_get_site(state, site_key, now_us, &info)) {
        out->rest_length_s = info.rest_length_s;
        out->warnings_7d = info.warnings_7d;
    }
    return true;
}

static void desk_scene_outcome_u64(core_buf_t *out, const char *key, uint64_t value) {
    core_buf_put_str(out, core_str_from_cstr(key));
    core_buf_put_u64(out, value);
    core_buf_put_char(out, '\n');
}

static void desk_scene_outcome_report(core_buf_t *out, const desk_scene *scene) {
    core_buf_put_str(out, core_str_from_cstr(scene->report_result));
    core_buf_put_char(out, '|');
    core_buf_put_str(out, core_str_from_cstr(scene->report_reason));
    core_buf_put_char(out, '|');
    core_buf_put_str(out, core_str_from_cstr(scene->report_url));
    core_buf_put_char(out, '\n');
    desk_scene_outcome_u64(out, "report_count=", scene->report_requests);
    desk_scene_outcome_u64(out, "submitted=", scene->report_submitted);
    desk_scene_outcome_u64(out, "stop_reason=", scene->report_stop_reason);
}

static void desk_scene_outcome_run(core_buf_t *out, desk_scene *scene, const desk_scene_site_snapshot *site) {
    desk_scene_outcome_u64(out, "run_result=", desk_scene_run_result(scene));
    desk_scene_outcome_u64(out, "run_stop=", desk_scene_run_stop_reason(scene));
    desk_scene_outcome_u64(out, "next_action=", desk_scene_run_next_action(scene));
    desk_scene_outcome_u64(out, "steps=", desk_scene_run_steps_taken(scene));
    desk_scene_outcome_u64(out, "site_stopped=", site->stopped);
    desk_scene_outcome_u64(out, "site_stop=", site->stop_reason);
    desk_scene_outcome_u64(out, "site_rest=", site->rest_length_s);
}

static void desk_scene_outcome_club(core_buf_t *out, const desk_scene *scene) {
    desk_scene_outcome_u64(out, "claims=", scene->claim_requests);
    desk_scene_outcome_u64(out, "blobs=", scene->blob_requests);
    desk_scene_outcome_u64(out, "reports=", scene->report_requests);
    desk_scene_outcome_u64(out, "renews=", scene->renew_requests);
}

bool desk_scene_outcome_text(desk_scene *scene, core_buf_t *out) {
    desk_scene_site_snapshot site = {0};
    if (out == NULL || !desk_scene_site_state(scene, &site)) return false;
    desk_scene_outcome_report(out, scene);
    desk_scene_outcome_run(out, scene, &site);
    desk_scene_outcome_club(out, scene);
    return !core_buf_overflow(out);
}

static bool desk_scene_add_digest(desk_scene *scene, simfs_t *sim, const char *path, const char *name) {
    size_t got = 0u;
    size_t path_len = strlen(path);
    uint8_t digest[WORK_HASH_BYTES];
    simfs_read read = {scene->scan_buf, sizeof scene->scan_buf, &got};
    if (scene->digest_count >= DESK_SCENE_DIGEST_MAX || path_len >= DESK_SCENE_DIGEST_PATH_BYTES) return false;
    if (simfs_read_all(sim, core_str_from_cstr(name), &read) != PORTS_KFS_OK) return false;
    if (!sha256_of(scene->scan_buf, got, digest)) return false;
    memcpy(scene->digest_entries[scene->digest_count].path, path, path_len + 1u);
    desk_scene_hex_lower(digest, WORK_HASH_BYTES, scene->digest_entries[scene->digest_count].hex);
    scene->digest_entries[scene->digest_count].hex[64] = '\0';
    scene->digest_count++;
    return true;
}

static bool desk_scene_collect_place(desk_scene *scene, simfs_t *sim, const char *place) {
    ports_kfs_t files = simfs_port(sim);
    char path_buf[DESK_SCENE_DIGEST_PATH_BYTES];
    uint32_t count = 0u;
    bool more = false;
    core_buf_t path;
    if (files.ops->list(files.ctx, core_str_from_cstr(""), (ports_kfs_page_t){scene->list_entries, 32u, &count, &more}) != PORTS_KFS_OK) {
        return false;
    }
    for (uint32_t idx = 0u; idx < count; idx++) {
        if (!core_buf_init(&path, path_buf, sizeof path_buf)) return false;
        core_buf_put_str(&path, core_str_from_cstr(place));
        core_buf_put_char(&path, '/');
        core_buf_put(&path, scene->list_entries[idx].name, scene->list_entries[idx].name_len);
        if (core_buf_overflow(&path)) return false;
        if (!desk_scene_add_digest(scene, sim, path_buf, scene->list_entries[idx].name)) return false;
    }
    return true;
}

static void desk_scene_sort_digest(desk_scene *scene) {
    desk_scene_digest_entry key;
    for (uint32_t idx = 1u; idx < scene->digest_count; idx++) {
        uint32_t pos = idx;
        key = scene->digest_entries[idx];
        while (pos > 0u && strcmp(scene->digest_entries[pos - 1u].path, key.path) > 0) {
            scene->digest_entries[pos] = scene->digest_entries[pos - 1u];
            pos--;
        }
        scene->digest_entries[pos] = key;
    }
}

static void desk_scene_format_digest(desk_scene *scene, core_buf_t *out) {
    for (uint32_t idx = 0u; idx < scene->digest_count; idx++) {
        core_buf_put_str(out, core_str_from_cstr(scene->digest_entries[idx].hex));
        core_buf_put_str(out, core_str_from_cstr("  "));
        core_buf_put_str(out, core_str_from_cstr(scene->digest_entries[idx].path));
        core_buf_put_char(out, '\n');
    }
}

bool desk_scene_listing(desk_scene *scene, uint32_t seed, uint32_t case_id, core_buf_t *out) {
    if (out == NULL || !desk_scene_run(scene, seed, case_id)) return false;
    scene->digest_count = 0u;
    if (!desk_scene_collect_place(scene, &scene->data_fs, "data")) return false;
    if (!desk_scene_collect_place(scene, &scene->blob_fs, "blobs")) return false;
    desk_scene_sort_digest(scene);
    desk_scene_format_digest(scene, out);
    return !core_buf_overflow(out) && scene->digest_count > 0u;
}
