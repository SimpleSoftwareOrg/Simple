#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/desk/ctl/desk_ctl.h"
#include "systems/desk/guest/console_lock/console_lock.h"
#include "systems/desk/work/verify_client/verify_client.h"

static const verify_client_state *desk_lm_verify_state(const desk_app *app) {
    uint32_t bytes = 0u;
    uint16_t selector = evhost_selector(&app->host, DESK_APP_SYSTEM, "work.verify_client");
    const verify_client_state *state = desk_app_selector_state(app, selector, &bytes);
    return bytes == sizeof *state ? state : NULL;
}

static uint32_t desk_lm_bound_count(const console_lock_state *con) {
    if (con == NULL) return 0u;
    return con->site_count > CONSOLE_SITES_MAX ? CONSOLE_SITES_MAX : con->site_count;
}

static bool desk_lm_of_loaded_playbook(const desk_ctl_parsed *cfg, const uint8_t hash[EV_BLOB_HASH_BYTES]) {
    return cfg->has_playbook != 0u && memcmp(cfg->playbook_hdr.playbook_hash, hash, EV_BLOB_HASH_BYTES) == 0;
}

static void desk_lm_refuse(uint16_t site_id, desk_ctl_parse_err *err) {
    char reason[DESK_CTL_REASON_MAX] = {0};
    core_buf_t line;
    if (core_buf_init(&line, reason, sizeof reason)) {
        core_buf_put_str(&line, core_str_from_cstr("landmark of a playbook that is not loaded: site "));
        core_buf_put_u64(&line, site_id);
    }
    desk_ctl_set_err(err, 0u, reason);
}

bool desk_ctl_landmarks_known(const desk_app *app, const desk_ctl_parsed *cfg, desk_ctl_parse_err *err) {
    const verify_client_state *state = desk_lm_verify_state(app);
    for (uint32_t idx = 0u; idx < cfg->landmark_count && idx < DESK_CTL_LANDMARKS_MAX; idx++) {
        const guest_console_landmark_set *named = &cfg->landmarks[idx];
        if (desk_lm_of_loaded_playbook(cfg, named->playbook_hash)) continue;
        if (verify_client_landmark_judge(state, named->playbook_hash) != VERIFY_CLIENT_JUDGE_PICTURE) continue;
        desk_lm_refuse(named->site_id, err);
        return false;
    }
    return true;
}

static bool desk_lm_is_named(const desk_ctl_state *ctl, const console_site_entry *bound) {
    const desk_ctl_parsed *cfg = &ctl->active_settings;
    if (ctl->settings_loaded == 0u) return false;
    for (uint32_t idx = 0u; idx < cfg->landmark_count && idx < DESK_CTL_LANDMARKS_MAX; idx++) {
        if (cfg->landmarks[idx].site_id == bound->site_id &&
            memcmp(cfg->landmarks[idx].playbook_hash, bound->playbook_hash, EV_BLOB_HASH_BYTES) == 0) return true;
    }
    return false;
}

void desk_ctl_landmarks_take_back(desk_app *app, const desk_ctl_state *ctl) {
    const console_lock_state *con = desk_app_selector_state(app, app->sel_console, NULL);
    uint32_t count = desk_lm_bound_count(con);
    if (con == NULL || console_lock_work_allowed(con)) return;
    for (uint32_t idx = 0u; idx < count; idx++) {
        guest_console_landmark_set nothing = {.site_id = con->sites[idx].site_id};
        if (desk_lm_is_named(ctl, &con->sites[idx])) continue;
        if (desk_app_push_input(app, GUEST_CONSOLE_LANDMARK_SET, &nothing, sizeof nothing) == DESK_APP_OK) return;
    }
}

const char *desk_ctl_landmark_way(const desk_app *app) {
    const console_lock_state *con = desk_app_selector_state(app, app->sel_console, NULL);
    const verify_client_state *state = desk_lm_verify_state(app);
    uint32_t count = desk_lm_bound_count(con);
    uint8_t judge = VERIFY_CLIENT_JUDGE_PICTURE;
    for (uint32_t idx = 0u; idx < count; idx++) {
        uint8_t site_judge = verify_client_landmark_judge(state, con->sites[idx].playbook_hash);
        if (site_judge < judge) judge = site_judge;
    }
    if (count == 0u) return "none";
    if (judge == VERIFY_CLIENT_JUDGE_PICTURE) return "picture";
    if (judge == VERIFY_CLIENT_JUDGE_MODEL) return "only a model can answer, without one the console stays locked";
    return "no loaded playbook checks it, the console stays locked";
}
