#include <string.h>

#include "apps/desk/ctl/desk_ctl.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/desk/guest/console_lock/console_lock.h"
#include "systems/desk/guest/input/input.h"
#include "systems/desk/guest/screen/screen.h"
#include "systems/desk/work/club_calls/club_calls.h"
#include "systems/desk/work/evidence/evidence.h"
#include "systems/desk/work/run/run.h"
#include "systems/desk/work/verify/verify.h"

static bool desk_apply_push(desk_app *app, uint16_t kind, const void *payload, uint32_t len) {
    return desk_app_push_input(app, kind, payload, len) == DESK_APP_OK;
}

static bool desk_apply_caps_diff(const input_state *inp, const guest_input_caps_set *want) {
    return inp->caps_set == 0u || inp->actions_cap != want->actions_per_run ||
           inp->runs_cap != want->runs_per_day ||
           inp->submits_cap != want->submits_per_site_per_day;
}

static bool desk_apply_seed_diff(const input_state *inp, uint64_t seed) {
    return inp->rng_seed != seed || (seed == 0u && inp->rng_state == 0u);
}

static bool desk_apply_frame_diff(const input_state *inp, const guest_input_frame_set *want) {
    return inp->frame_width != want->width || inp->frame_height != want->height;
}

static bool desk_apply_input_settings(desk_app *app, const desk_ctl_parsed *cfg, bool *emitted) {
    const input_state *inp = desk_app_selector_state(app, app->sel_input, NULL);
    if (inp == NULL) return true;
    if (cfg->has_input_caps != 0u && desk_apply_caps_diff(inp, &cfg->input_caps)) {
        *emitted = true;
        return desk_apply_push(app, GUEST_INPUT_CAPS_SET, &cfg->input_caps, sizeof cfg->input_caps);
    }
    if (cfg->has_input_seed != 0u && desk_apply_seed_diff(inp, cfg->input_seed)) {
        guest_input_seed_set seed_ev = {.seed = cfg->input_seed};
        *emitted = true;
        return desk_apply_push(app, GUEST_INPUT_SEED_SET, &seed_ev, sizeof seed_ev);
    }
    if (cfg->has_input_frame != 0u && desk_apply_frame_diff(inp, &cfg->input_frame)) {
        *emitted = true;
        return desk_apply_push(app, GUEST_INPUT_FRAME_SET, &cfg->input_frame, sizeof cfg->input_frame);
    }
    return true;
}

static bool desk_apply_screen_diff(const screen_state *scr, const guest_screen_size_set *want) {
    return scr != NULL && (scr->size_set == 0u || scr->display_width != want->width ||
                           scr->display_height != want->height);
}

static bool desk_apply_console_diff(const console_lock_state *con,
                                    const guest_console_settings_set *want) {
    return con != NULL && (con->settings_set == 0u || con->probe_limit_ticks != want->probe_limit_ticks ||
                           con->rest_ticks != want->rest_ticks);
}

static bool desk_apply_screen_and_console(desk_app *app, const desk_ctl_parsed *cfg, bool *emitted) {
    const screen_state *scr = desk_app_selector_state(app, app->sel_screen, NULL);
    const console_lock_state *con = desk_app_selector_state(app, app->sel_console, NULL);
    if (cfg->has_screen_size != 0u && desk_apply_screen_diff(scr, &cfg->screen_size)) {
        *emitted = true;
        return desk_apply_push(app, GUEST_SCREEN_SIZE_SET, &cfg->screen_size, sizeof cfg->screen_size);
    }
    if (cfg->has_console_cfg != 0u && desk_apply_console_diff(con, &cfg->console_cfg)) {
        *emitted = true;
        return desk_apply_push(app, GUEST_CONSOLE_SETTINGS_SET, &cfg->console_cfg, sizeof cfg->console_cfg);
    }
    return true;
}

static bool desk_apply_landmark_matches(const console_lock_state *con,
                                        const guest_console_landmark_set *want) {
    uint32_t count = con->site_count > CONSOLE_SITES_MAX ? CONSOLE_SITES_MAX : con->site_count;
    for (uint32_t idx = 0u; idx < count; idx++) {
        if (con->sites[idx].site_id == want->site_id) {
            return con->sites[idx].landmark_code == want->landmark_code &&
                   memcmp(con->sites[idx].playbook_hash, want->playbook_hash, EV_BLOB_HASH_BYTES) == 0;
        }
    }
    return false;
}

static bool desk_apply_landmarks(desk_app *app, const desk_ctl_parsed *cfg, bool *emitted) {
    const console_lock_state *con = desk_app_selector_state(app, app->sel_console, NULL);
    if (con == NULL) return true;
    for (uint32_t idx = 0u; idx < cfg->landmark_count; idx++) {
        if (!desk_apply_landmark_matches(con, &cfg->landmarks[idx])) {
            *emitted = true;
            return desk_apply_push(app, GUEST_CONSOLE_LANDMARK_SET, &cfg->landmarks[idx],
                                   sizeof cfg->landmarks[idx]);
        }
    }
    return true;
}

static bool desk_apply_rest_diff(const site_rest_state *srest, const work_site_rest_set *want) {
    return srest != NULL && (srest->has_run_gap == 0u || srest->warning_rest_s != want->warning_rest_s ||
                             srest->other_rest_s != want->other_rest_s || srest->run_gap_s != want->run_gap_s);
}

static bool desk_apply_hours_diff(const site_rest_state *srest, const club_calls_state *club,
                                  const work_site_hours_set *want) {
    if (srest == NULL || club == NULL) return false;
    if (srest->hours_enabled != want->enabled || srest->work_start_min != want->start_min_utc ||
        srest->work_end_min != want->end_min_utc) {
        return true;
    }
    return club->hours_enabled != want->enabled || club->work_start_min != want->start_min_utc ||
           club->work_end_min != want->end_min_utc;
}

static bool desk_apply_site_rest_settings(desk_app *app, const desk_ctl_parsed *cfg, bool *emitted) {
    const site_rest_state *srest = desk_app_selector_state(app, app->sel_site_rest, NULL);
    const club_calls_state *club = desk_app_selector_state(app, app->sel_club_calls, NULL);
    if (cfg->has_rest != 0u && desk_apply_rest_diff(srest, &cfg->rest)) {
        *emitted = true;
        return desk_apply_push(app, WORK_SITE_REST_SET, &cfg->rest, sizeof cfg->rest);
    }
    if (cfg->has_hours != 0u && desk_apply_hours_diff(srest, club, &cfg->hours)) {
        *emitted = true;
        return desk_apply_push(app, WORK_SITE_HOURS_SET, &cfg->hours, sizeof cfg->hours);
    }
    return true;
}

static bool desk_apply_verify_diff(const run_state *run, const verify_state *ver, uint32_t ticks) {
    if (run == NULL || ver == NULL) return false;
    return run->verify_timeout_set == 0u || run->verify_timeout_ticks != ticks ||
           ver->verify_timeout_set == 0u || ver->verify_timeout_ticks != ticks;
}

static bool desk_apply_wait_diff(const run_state *run, const verify_state *ver, uint32_t ticks) {
    if (run == NULL || ver == NULL) return false;
    return run->readback_wait_set == 0u || run->readback_wait_ticks != ticks ||
           ver->rb_defer_set == 0u || ver->rb_defer_limit != ticks;
}

static bool desk_apply_timers(desk_app *app, const desk_ctl_parsed *cfg, bool *emitted) {
    const run_state *run = desk_app_selector_state(app, app->sel_run, NULL);
    const verify_state *ver = desk_app_selector_state(app, app->sel_verify, NULL);
    if (cfg->has_verify_timeout != 0u && desk_apply_verify_diff(run, ver, cfg->verify_timeout_ticks)) {
        work_verify_timeout_set timeout_ev = {.timeout_ticks = cfg->verify_timeout_ticks};
        *emitted = true;
        return desk_apply_push(app, WORK_VERIFY_TIMEOUT_SET, &timeout_ev, sizeof timeout_ev);
    }
    if (cfg->has_readback_wait != 0u && desk_apply_wait_diff(run, ver, cfg->readback_wait_ticks)) {
        work_readback_wait_set wait_ev = {.wait_ticks = cfg->readback_wait_ticks};
        *emitted = true;
        return desk_apply_push(app, WORK_READBACK_WAIT_SET, &wait_ev, sizeof wait_ev);
    }
    return true;
}

static bool desk_apply_club_nums_same(const club_calls_config *cur, const work_club_config_set *hdr) {
    return cur->configured != 0u && cur->lease_renew_s == hdr->lease_renew_s &&
           cur->report_backoff_base_s == hdr->report_backoff_base_s &&
           cur->report_backoff_max_s == hdr->report_backoff_max_s && cur->budget_ms == hdr->budget_ms;
}

static bool desk_apply_club_same(const club_calls_config *cur, const desk_ctl_parsed *cfg) {
    const work_club_config_set *hdr = &cfg->club_cfg_hdr;
    if (!desk_apply_club_nums_same(cur, hdr)) return false;
    if (cur->host_bytes != hdr->host_bytes || cur->path_bytes != hdr->path_bytes ||
        cur->secret_name_bytes != hdr->secret_name_bytes) {
        return false;
    }
    return memcmp(cur->host, cfg->club_host, hdr->host_bytes) == 0 &&
           memcmp(cur->path, cfg->club_path, hdr->path_bytes) == 0 &&
           memcmp(cur->secret_name, cfg->club_secret, hdr->secret_name_bytes) == 0;
}

static bool desk_apply_club_cfg(desk_app *app, desk_ctl_state *ctl, bool *emitted) {
    const club_calls_state *club = desk_app_selector_state(app, app->sel_club_calls, NULL);
    const desk_ctl_parsed *cfg = &ctl->active_settings;
    club_calls_config_text parts;
    uint32_t packed;
    if (club == NULL || cfg->has_club_cfg == 0u || desk_apply_club_same(&club->config, cfg)) return true;
    parts = (club_calls_config_text){
        .host = {cfg->club_host, cfg->club_cfg_hdr.host_bytes},
        .path = {cfg->club_path, cfg->club_cfg_hdr.path_bytes},
        .secret_name = {cfg->club_secret, cfg->club_cfg_hdr.secret_name_bytes},
    };
    packed = club_calls_pack_config(&cfg->club_cfg_hdr, &parts, ctl->pack_buf, sizeof ctl->pack_buf);
    if (packed == 0u) return false;
    *emitted = true;
    return desk_apply_push(app, WORK_CLUB_CONFIG_SET, ctl->pack_buf, packed);
}

static bool desk_apply_classes_same(const evidence_state *evi, const desk_ctl_class_spec *want) {
    uint32_t count = evi->playbook_count > EVIDENCE_MAX_PLAYBOOKS ? EVIDENCE_MAX_PLAYBOOKS : evi->playbook_count;
    for (uint32_t idx = 0u; idx < count; idx++) {
        const evidence_playbook *book = &evi->playbooks[idx];
        if (book->used != 0u && memcmp(book->playbook_hash, want->playbook_hash, WORK_HASH_BYTES) == 0) {
            return book->has_classes != 0u && book->step_count == want->step_count &&
                   memcmp(book->step_classes, want->classes, want->step_count) == 0;
        }
    }
    return false;
}

static bool desk_apply_push_classes(desk_app *app, desk_ctl_state *ctl,
                                    const desk_ctl_class_spec *spec, bool *emitted) {
    work_step_classes_set hdr = {.step_count = spec->step_count};
    uint32_t packed;
    memcpy(hdr.playbook_hash, spec->playbook_hash, WORK_HASH_BYTES);
    packed = evidence_pack_step_classes(&hdr, spec->classes, ctl->pack_buf, sizeof ctl->pack_buf);
    if (packed == 0u) return false;
    *emitted = true;
    return desk_apply_push(app, WORK_STEP_CLASSES_SET, ctl->pack_buf, packed);
}

static bool desk_apply_evidence_settings(desk_app *app, desk_ctl_state *ctl, bool *emitted) {
    const evidence_state *evi = desk_app_selector_state(app, app->sel_evidence, NULL);
    const desk_ctl_parsed *cfg = &ctl->active_settings;
    if (evi == NULL) return true;
    if (cfg->has_retention != 0u && (evi->short_span_s != cfg->retention.short_span_s ||
                                     evi->keep_span_s != cfg->retention.keep_span_s)) {
        *emitted = true;
        return desk_apply_push(app, WORK_RETENTION_SET, &cfg->retention, sizeof cfg->retention);
    }
    for (uint32_t idx = 0u; idx < cfg->class_count; idx++) {
        if (!desk_apply_classes_same(evi, &cfg->classes[idx])) {
            return desk_apply_push_classes(app, ctl, &cfg->classes[idx], emitted);
        }
    }
    return true;
}

static bool desk_apply_playbook_same(const run_state *run, const desk_ctl_parsed *cfg) {
    if (run->has_playbook == 0u || run->step_count != cfg->playbook_hdr.step_count ||
        run->gate_step != cfg->playbook_hdr.gate_step ||
        run->wait_budget_ticks != cfg->playbook_hdr.wait_budget_ticks ||
        run->step_cap != cfg->playbook_hdr.step_cap) {
        return false;
    }
    if (memcmp(run->playbook_hash, cfg->playbook_hdr.playbook_hash, WORK_HASH_BYTES) != 0) return false;
    return memcmp(run->steps, cfg->playbook_steps,
                  (size_t)cfg->playbook_hdr.step_count * sizeof(work_step)) == 0;
}

static bool desk_apply_readback_same(const verify_state *ver, const desk_ctl_parsed *cfg) {
    uint16_t want_tries = cfg->readback_hdr.max_tries == 0u ? WORK_READBACK_TRIES_DEFAULT : cfg->readback_hdr.max_tries;
    uint16_t want_space = cfg->readback_hdr.spacing_ticks == 0u ? WORK_READBACK_SPACING_DEFAULT
                                                                : cfg->readback_hdr.spacing_ticks;
    if (ver->has_readback == 0u || ver->readback_step_count != cfg->readback_hdr.step_count ||
        ver->readback_address_step != cfg->readback_hdr.address_step ||
        ver->readback_max_tries != want_tries || ver->readback_spacing_ticks != want_space) {
        return false;
    }
    return memcmp(ver->readback_steps, cfg->readback_steps,
                  (size_t)cfg->readback_hdr.step_count * sizeof(work_step)) == 0;
}

static bool desk_apply_push_playbook(desk_app *app, desk_ctl_state *ctl, bool *emitted) {
    const desk_ctl_parsed *cfg = &ctl->active_settings;
    uint32_t packed = run_pack_playbook(&cfg->playbook_hdr, cfg->playbook_steps,
                                        ctl->pack_buf, sizeof ctl->pack_buf);
    if (packed == 0u) return false;
    *emitted = true;
    return desk_apply_push(app, WORK_PLAYBOOK_LOADED, ctl->pack_buf, packed);
}

static bool desk_apply_push_readback(desk_app *app, desk_ctl_state *ctl, bool *emitted) {
    const desk_ctl_parsed *cfg = &ctl->active_settings;
    uint32_t packed = verify_pack_readback(&cfg->readback_hdr, cfg->readback_steps,
                                           ctl->pack_buf, sizeof ctl->pack_buf);
    if (packed == 0u) return false;
    *emitted = true;
    return desk_apply_push(app, WORK_READBACK_LOADED, ctl->pack_buf, packed);
}

static bool desk_apply_push_playbook_mods(desk_app *app, desk_ctl_state *ctl, bool *emitted) {
    const desk_ctl_parsed *cfg = &ctl->active_settings;
    work_playbook_mods_set hdr = {.step_count = cfg->playbook_hdr.step_count};
    uint32_t packed;
    memcpy(hdr.playbook_hash, cfg->playbook_hdr.playbook_hash, WORK_HASH_BYTES);
    packed = run_pack_playbook_mods(&hdr, cfg->playbook_mods, ctl->pack_buf, sizeof ctl->pack_buf);
    if (packed == 0u) return false;
    *emitted = true;
    return desk_apply_push(app, WORK_PLAYBOOK_MODS_SET, ctl->pack_buf, packed);
}

static bool desk_apply_playbook_or_mods(desk_app *app, desk_ctl_state *ctl, const run_state *run, bool *emitted) {
    const desk_ctl_parsed *cfg = &ctl->active_settings;
    if (!desk_apply_playbook_same(run, cfg)) return !run_is_active(run) && desk_apply_push_playbook(app, ctl, emitted);
    if (memcmp(run->step_mods, cfg->playbook_mods, cfg->playbook_hdr.step_count) != 0) {
        return !run_is_active(run) && desk_apply_push_playbook_mods(app, ctl, emitted);
    }
    return true;
}

static bool desk_apply_books(desk_app *app, desk_ctl_state *ctl, bool *emitted) {
    const run_state *run = desk_app_selector_state(app, app->sel_run, NULL);
    const verify_state *ver = desk_app_selector_state(app, app->sel_verify, NULL);
    const desk_ctl_parsed *cfg = &ctl->active_settings;
    if (run != NULL && cfg->has_playbook != 0u &&
        (!desk_apply_playbook_same(run, cfg) || memcmp(run->step_mods, cfg->playbook_mods, cfg->playbook_hdr.step_count) != 0)) {
        return desk_apply_playbook_or_mods(app, ctl, run, emitted);
    }
    if (ver != NULL && cfg->has_readback != 0u && !desk_apply_readback_same(ver, cfg)) {
        return desk_apply_push_readback(app, ctl, emitted);
    }
    return true;
}

static bool desk_apply_guest_group(desk_app *app, desk_ctl_state *ctl, bool *emitted) {
    (void)desk_apply_input_settings(app, &ctl->active_settings, emitted);
    if (!*emitted) (void)desk_apply_screen_and_console(app, &ctl->active_settings, emitted);
    if (!*emitted) (void)desk_apply_landmarks(app, &ctl->active_settings, emitted);
    return *emitted;
}

static bool desk_apply_media_dir(desk_app *app, desk_ctl_state *ctl, bool *emitted) {
    const run_state *run = desk_app_selector_state(app, app->sel_run, NULL);
    const desk_ctl_parsed *cfg = &ctl->active_settings;
    work_media_dir_set hdr = {.path_bytes = cfg->guest_media_dir_len};
    uint32_t total = 0u;
    size_t raw_total = sizeof hdr + cfg->guest_media_dir_len;
    if (run == NULL || cfg->has_guest_media_dir == 0u || cfg->guest_media_dir_len == 0u) return true;
    if (run->media_dir_len == cfg->guest_media_dir_len &&
        memcmp(run->media_dir, cfg->guest_media_dir, cfg->guest_media_dir_len) == 0) {
        return true;
    }
    if (raw_total > UINT32_MAX) return false;
    memcpy(&total, &raw_total, sizeof total);
    memcpy(ctl->pack_buf, &hdr, sizeof hdr);
    memcpy(ctl->pack_buf + sizeof hdr, cfg->guest_media_dir, cfg->guest_media_dir_len);
    *emitted = true;
    return desk_apply_push(app, WORK_MEDIA_DIR_SET, ctl->pack_buf, total);
}

static bool desk_apply_work_group(desk_app *app, desk_ctl_state *ctl, bool *emitted) {
    (void)desk_apply_site_rest_settings(app, &ctl->active_settings, emitted);
    if (!*emitted) (void)desk_apply_timers(app, &ctl->active_settings, emitted);
    if (!*emitted) (void)desk_apply_club_cfg(app, ctl, emitted);
    if (!*emitted) (void)desk_apply_media_dir(app, ctl, emitted);
    if (!*emitted) (void)desk_apply_evidence_settings(app, ctl, emitted);
    if (!*emitted) (void)desk_apply_books(app, ctl, emitted);
    return *emitted;
}

bool desk_ctl_apply_next_setting(desk_app *app, desk_ctl_state *ctl) {
    bool emitted = false;
    if (app == NULL || ctl == NULL || ctl->settings_loaded == 0u || ctl->settings_dirty_apply == 0u) {
        return false;
    }
    if (!desk_apply_guest_group(app, ctl, &emitted)) {
        (void)desk_apply_work_group(app, ctl, &emitted);
    }
    if (!emitted) ctl->settings_dirty_apply = 0u;
    return emitted;
}

typedef struct desk_cfg_read_req {
    core_str_t file_name;
    size_t max_bytes;
} desk_cfg_read_req;

static bool desk_cfg_stat_ref(desk_ctl_state *ctl, core_str_t fname, desk_ctl_parse_err *err) {
    desk_ctl_stat_info info;
    if (!desk_ctl_join_path(core_str_from_cstr(ctl->settings_dir_path), fname, ctl->path_scratch)) {
        desk_ctl_set_err(err, 0u, "ref_path_too_long");
        return false;
    }
    if (ctl->stat_port.ops->probe(ctl->stat_port.context, ctl->path_scratch, &info) != DESK_CTL_STAT_REGULAR) {
        desk_ctl_set_err(err, 0u, "ref_file_missing_or_bad");
        return false;
    }
    if (!desk_ctl_file_owner_mode_ok(&info, ctl->owner_uid)) {
        desk_ctl_set_err(err, 0u, "ref_file_bad_owner_or_mode");
        return false;
    }
    return true;
}

static bool desk_cfg_read_checked(desk_ctl_state *ctl, const desk_cfg_read_req *req,
                                  size_t *out_len, desk_ctl_parse_err *err) {
    if (!desk_cfg_stat_ref(ctl, req->file_name, err)) return false;
    if (ctl->settings_files.ops->read_all(ctl->settings_files.ctx, req->file_name,
                                          ctl->file_buf, req->max_bytes, out_len) != PORTS_KFS_OK) {
        desk_ctl_set_err(err, 0u, "ref_file_read_failed");
        return false;
    }
    return true;
}

static void desk_cfg_record_error(desk_ctl_state *ctl, const desk_ctl_parse_err *err) {
    if (ctl->settings_errors < UINT64_MAX) ctl->settings_errors++;
    ctl->settings_error_line = err->line;
    desk_ctl_copy_reason(ctl->settings_error_reason, err->reason);
    ctl->status_dirty = 1u;
}

static bool desk_cfg_load_playbook_ref(desk_ctl_state *ctl, desk_ctl_parse_err *err) {
    size_t got = 0u;
    desk_cfg_read_req req = {{ctl->stage_settings.playbook_file, ctl->stage_settings.playbook_file_len},
                             PLAYBOOK_FILE_MAX};
    desk_pb_input pb_in;
    if (!desk_cfg_read_checked(ctl, &req, &got, err)) return false;
    pb_in = (desk_pb_input){{(const char *)ctl->file_buf, got},
                            ctl->stage_settings.playbook_expected_hash, &ctl->playbook_scratch};
    return desk_pb_convert_file(&pb_in, &ctl->stage_settings, err);
}

static bool desk_cfg_load_readback_ref(desk_ctl_state *ctl, desk_ctl_parse_err *err) {
    size_t got = 0u;
    desk_cfg_read_req req = {{ctl->stage_settings.readback_file, ctl->stage_settings.readback_file_len},
                             DESK_CTL_READBACK_FILE_MAX};
    if (!desk_cfg_read_checked(ctl, &req, &got, err)) return false;
    return desk_pb_parse_readback_file((core_str_t){(const char *)ctl->file_buf, got},
                                       ctl->stage_settings.readback_expected_hash,
                                       &ctl->stage_settings, err);
}

static bool desk_cfg_read_refs(desk_ctl_state *ctl, desk_ctl_parse_err *err) {
    if (ctl->stage_settings.has_playbook_ref != 0u && !desk_cfg_load_playbook_ref(ctl, err)) return false;
    return ctl->stage_settings.has_readback_ref == 0u || desk_cfg_load_readback_ref(ctl, err);
}

static bool desk_cfg_validate_stat(desk_ctl_state *ctl, const desk_ctl_stat_info *info,
                                   desk_ctl_stat_rc stat_rc) {
    desk_ctl_parse_err err = {0};
    if (stat_rc != DESK_CTL_STAT_REGULAR) {
        desk_ctl_set_err(&err, 0u, stat_rc == DESK_CTL_STAT_SYMLINK ? "settings_symlink" : "settings_unavailable");
        desk_cfg_record_error(ctl, &err);
        return false;
    }
    if (info->owner_uid != ctl->owner_uid) {
        desk_ctl_set_err(&err, 0u, "settings_bad_owner");
        desk_cfg_record_error(ctl, &err);
        return false;
    }
    if ((info->mode & 0022u) != 0u) {
        desk_ctl_set_err(&err, 0u, "settings_writable_by_others");
        desk_cfg_record_error(ctl, &err);
        return false;
    }
    return true;
}

static bool desk_cfg_read_settings_bytes(desk_ctl_state *ctl, size_t *got,
                                         uint8_t digest[32], desk_ctl_parse_err *err) {
    if (ctl->settings_files.ops->read_all(ctl->settings_files.ctx,
                                          core_str_from_cstr(ctl->settings_file_name),
                                          ctl->file_buf, DESK_CTL_SETTINGS_FILE_MAX, got) != PORTS_KFS_OK) {
        desk_ctl_set_err(err, 0u, "settings_read_failed");
        return false;
    }
    if (!sha256_of(ctl->file_buf, *got, digest)) {
        desk_ctl_set_err(err, 0u, "settings_hash_failed");
        return false;
    }
    return true;
}

static bool desk_cfg_read_and_parse(desk_ctl_state *ctl, bool force, bool *unchanged,
                                    desk_ctl_parse_err *err) {
    size_t got = 0u;
    uint8_t digest[32];
    *unchanged = false;
    if (!desk_cfg_read_settings_bytes(ctl, &got, digest, err)) return false;
    if (!force && ctl->settings_hash_seen != 0u && memcmp(ctl->last_settings_hash, digest, 32u) == 0) {
        *unchanged = true;
        return true;
    }
    memcpy(ctl->last_settings_hash, digest, 32u);
    ctl->settings_hash_seen = 1u;
    return desk_ctl_parse_settings((core_str_t){(const char *)ctl->file_buf, got},
                                   (core_str_t){ctl->verifier_secret_name, ctl->verifier_secret_len},
                                   &ctl->stage_settings, err) &&
           desk_cfg_read_refs(ctl, err);
}

static void desk_cfg_commit_stage(desk_ctl_state *ctl) {
    ctl->active_settings = ctl->stage_settings;
    ctl->settings_loaded = 1u;
    ctl->settings_dirty_apply = 1u;
    ctl->settings_error_line = 0u;
    memset(ctl->settings_error_reason, 0, sizeof ctl->settings_error_reason);
    ctl->status_dirty = 1u;
}

bool desk_ctl_settings_load(desk_app *app, desk_ctl_state *ctl, bool force) {
    desk_ctl_stat_info info = {0};
    desk_ctl_stat_rc stat_rc;
    desk_ctl_parse_err err = {0};
    bool unchanged = false;
    (void)app;
    if (ctl == NULL || ctl->has_settings == 0u || ctl->stat_port.ops == NULL) return false;
    stat_rc = ctl->stat_port.ops->probe(ctl->stat_port.context, ctl->settings_full_path, &info);
    if (!desk_cfg_validate_stat(ctl, &info, stat_rc)) return false;
    if (!desk_cfg_read_and_parse(ctl, force, &unchanged, &err)) { desk_cfg_record_error(ctl, &err); return false; }
    if (!unchanged) desk_cfg_commit_stage(ctl);
    return true;
}
