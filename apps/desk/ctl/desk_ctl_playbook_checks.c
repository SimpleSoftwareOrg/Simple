#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/desk/ctl/desk_ctl.h"
#include "systems/desk/work/run/run.h"
#include "systems/desk/work/verify/verify.h"
#include "systems/desk/work/verify_client/verify_client.h"

static void desk_ctl_playbook_reason_text(desk_ctl_state *ctl, const char *kind,
                                          const uint8_t hash[WORK_HASH_BYTES]) {
    char hex[DESK_CTL_HASH_SIGNS + 1u];
    size_t len = strlen(kind);
    if (len > DESK_CTL_REASON_MAX - 1u) len = DESK_CTL_REASON_MAX - 1u;
    desk_ctl_hex_lower(hash, WORK_HASH_BYTES, hex);
    hex[DESK_CTL_HASH_SIGNS] = '\0';
    memset(ctl->settings_error_reason, 0, sizeof ctl->settings_error_reason);
    memcpy(ctl->settings_error_reason, kind, len);
    ctl->settings_error_reason[len] = ':';
    memcpy(ctl->settings_error_reason + len + 1u, hex, sizeof hex);
}

static void desk_ctl_playbook_refuse(desk_ctl_state *ctl, desk_ctl_parse_err *err,
                                     const char *kind, const uint8_t hash[WORK_HASH_BYTES]) {
    desk_ctl_playbook_reason_text(ctl, kind, hash);
    memset(err->key, 0, sizeof err->key);
    memset(err->reason, 0, sizeof err->reason);
    err->line = 0u;
}

static bool desk_ctl_playbook_crop_ok(desk_app *app, const desk_ctl_crop_blob *blob,
                                      desk_ctl_state *ctl, desk_ctl_parse_err *err) {
    uint32_t bytes = 0u;
    const unsigned char *window = blobs_window(&app->blobs_drv, blob->hash, &bytes);
    if (window == NULL) {
        desk_ctl_playbook_refuse(ctl, err, "crop_blob_missing", blob->hash);
        return false;
    }
    if (bytes != blob->length) {
        desk_ctl_playbook_refuse(ctl, err, "crop_blob_size", blob->hash);
        return false;
    }
    return true;
}

bool desk_ctl_playbook_crops_ok(desk_app *app, desk_ctl_state *ctl, desk_ctl_parse_err *err) {
    const desk_ctl_crop_blobs *blobs;
    if (app == NULL || ctl == NULL || err == NULL) return false;
    blobs = &ctl->stage_settings.crop_blobs;
    if (blobs->count > DESK_CTL_CROP_BLOBS_MAX) return false;
    for (uint32_t index = 0u; index < blobs->count; index++) {
        if (!desk_ctl_playbook_crop_ok(app, &blobs->blobs[index], ctl, err)) return false;
    }
    return true;
}

void desk_ctl_settings_record_error(desk_ctl_state *ctl, const desk_ctl_parse_err *err) {
    if (ctl == NULL || err == NULL) return;
    if (ctl->settings_errors < UINT64_MAX) ctl->settings_errors++;
    ctl->settings_error_line = err->line;
    if (err->reason[0] != '\0') {
        memset(ctl->settings_error_reason, 0, sizeof ctl->settings_error_reason);
        desk_ctl_copy_reason(ctl->settings_error_reason, err->reason);
    }
    ctl->status_dirty = 1u;
}

static bool desk_ctl_playbook_loaded_hash(const desk_app *app, uint8_t out_hash[WORK_HASH_BYTES]) {
    uint32_t bytes = 0u;
    uint16_t selector;
    const verify_client_state *state;
    if (app == NULL) return false;
    selector = evhost_selector(&app->host, DESK_APP_SYSTEM, "work.verify_client");
    state = desk_app_selector_state(app, selector, &bytes);
    if (state == NULL || bytes != sizeof *state) return false;
    return verify_client_checks_loaded(state, out_hash);
}

static bool desk_ctl_playbook_checks_needed(const desk_app *app, const desk_ctl_parsed *cfg) {
    uint8_t loaded[WORK_HASH_BYTES];
    if (cfg->screen_checks_hdr.record_count == 0u) return false;
    if (!desk_ctl_playbook_loaded_hash(app, loaded)) return true;
    return memcmp(loaded, cfg->screen_checks_hdr.playbook_hash, WORK_HASH_BYTES) != 0;
}

static bool desk_ctl_playbook_push_screen_checks(desk_app *app, desk_ctl_state *ctl,
                                                 bool *emitted) {
    const desk_ctl_parsed *cfg = &ctl->active_settings;
    const work_screen_checks_loaded *header = &cfg->screen_checks_hdr;
    uint32_t count = header->record_count;
    uint32_t tail_bytes;
    uint32_t total;
    evhost_input input;
    if (count == 0u || count > WORK_SCREEN_CHECKS_MAX) return false;
    tail_bytes = count * WORK_SCREEN_CHECK_BYTES;
    total = WORK_SCREEN_CHECKS_LOADED_BYTES + tail_bytes;
    if (sizeof ctl->pack_buf < total) return false;
    memcpy(ctl->pack_buf, header, sizeof *header);
    memcpy(ctl->pack_buf + sizeof *header, cfg->screen_checks, tail_bytes);
    input = (evhost_input){.system = DESK_APP_SYSTEM, .kind = WORK_SCREEN_CHECKS_LOADED,
                           .len = total, .payload = ctl->pack_buf};
    *emitted = true;
    return evhost_push(&app->host, &input) == EVHOST_OK;
}

bool desk_ctl_playbook_checks_sync(desk_app *app, desk_ctl_state *ctl, bool *emitted) {
    if (app == NULL || ctl == NULL || emitted == NULL) return false;
    if (*emitted) return false;
    if (ctl->active_settings.has_playbook == 0u) return true;
    if (!desk_ctl_playbook_checks_needed(app, &ctl->active_settings)) return true;
    return desk_ctl_playbook_push_screen_checks(app, ctl, emitted);
}

static bool desk_ctl_books_push(desk_app *app, uint16_t kind, const void *payload, uint32_t len) {
    return desk_app_push_input(app, kind, payload, len) == DESK_APP_OK;
}

static bool desk_ctl_books_playbook_same(const run_state *run, const desk_ctl_parsed *cfg) {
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

static bool desk_ctl_books_readback_same(const verify_state *ver, const desk_ctl_parsed *cfg) {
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

static bool desk_ctl_books_push_playbook(desk_app *app, desk_ctl_state *ctl, bool *emitted) {
    const desk_ctl_parsed *cfg = &ctl->active_settings;
    uint32_t packed = run_pack_playbook(&cfg->playbook_hdr, cfg->playbook_steps,
                                        ctl->pack_buf, sizeof ctl->pack_buf);
    if (packed == 0u) return false;
    *emitted = true;
    return desk_ctl_books_push(app, WORK_PLAYBOOK_LOADED, ctl->pack_buf, packed);
}

static bool desk_ctl_books_push_readback(desk_app *app, desk_ctl_state *ctl, bool *emitted) {
    const desk_ctl_parsed *cfg = &ctl->active_settings;
    uint32_t packed = verify_pack_readback(&cfg->readback_hdr, cfg->readback_steps,
                                           ctl->pack_buf, sizeof ctl->pack_buf);
    if (packed == 0u) return false;
    *emitted = true;
    return desk_ctl_books_push(app, WORK_READBACK_LOADED, ctl->pack_buf, packed);
}

static bool desk_ctl_books_push_mods(desk_app *app, desk_ctl_state *ctl, bool *emitted) {
    const desk_ctl_parsed *cfg = &ctl->active_settings;
    work_playbook_mods_set hdr = {.step_count = cfg->playbook_hdr.step_count};
    uint32_t packed;
    memcpy(hdr.playbook_hash, cfg->playbook_hdr.playbook_hash, WORK_HASH_BYTES);
    packed = run_pack_playbook_mods(&hdr, cfg->playbook_mods, ctl->pack_buf, sizeof ctl->pack_buf);
    if (packed == 0u) return false;
    *emitted = true;
    return desk_ctl_books_push(app, WORK_PLAYBOOK_MODS_SET, ctl->pack_buf, packed);
}

static bool desk_ctl_books_playbook_or_mods(desk_app *app, desk_ctl_state *ctl,
                                            const run_state *run, bool *emitted) {
    const desk_ctl_parsed *cfg = &ctl->active_settings;
    if (!desk_ctl_books_playbook_same(run, cfg)) {
        return !run_is_active(run) && desk_ctl_books_push_playbook(app, ctl, emitted);
    }
    if (memcmp(run->step_mods, cfg->playbook_mods, cfg->playbook_hdr.step_count) != 0) {
        return !run_is_active(run) && desk_ctl_books_push_mods(app, ctl, emitted);
    }
    return true;
}

static bool desk_ctl_books_playbook_pending(const run_state *run, const desk_ctl_parsed *cfg) {
    if (run == NULL || cfg->has_playbook == 0u) return false;
    if (!desk_ctl_books_playbook_same(run, cfg)) return true;
    return memcmp(run->step_mods, cfg->playbook_mods, cfg->playbook_hdr.step_count) != 0;
}

static bool desk_ctl_playbook_checks_sync_pair(desk_app *app, desk_ctl_state *ctl, bool *emitted) {
    if (!desk_ctl_playbook_checks_sync(app, ctl, emitted)) return false;
    if (*emitted) return true;
    return desk_ctl_control_checks_sync(app, ctl, emitted);
}

bool desk_ctl_books_apply(desk_app *app, desk_ctl_state *ctl, bool *emitted) {
    const run_state *run = desk_app_selector_state(app, app->sel_run, NULL);
    const verify_state *ver = desk_app_selector_state(app, app->sel_verify, NULL);
    const desk_ctl_parsed *cfg = &ctl->active_settings;
    if (desk_ctl_books_playbook_pending(run, cfg)) {
        return desk_ctl_books_playbook_or_mods(app, ctl, run, emitted);
    }
    if (run != NULL && cfg->has_playbook != 0u) {
        if (!desk_ctl_playbook_checks_sync_pair(app, ctl, emitted)) return false;
        if (*emitted) return true;
    }
    if (ver != NULL && cfg->has_readback != 0u && !desk_ctl_books_readback_same(ver, cfg)) {
        return desk_ctl_books_push_readback(app, ctl, emitted);
    }
    return true;
}
