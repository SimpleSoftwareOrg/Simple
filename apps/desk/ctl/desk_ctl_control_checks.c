#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/desk/ctl/desk_ctl.h"
#include "systems/desk/work/verify_client/verify_client.h"

static bool desk_ctl_control_loaded_hash(const desk_app *app, uint8_t out_hash[WORK_HASH_BYTES]) {
    uint32_t bytes = 0u;
    uint16_t selector;
    const verify_client_state *state;
    if (app == NULL) return false;
    selector = evhost_selector(&app->host, DESK_APP_SYSTEM, "work.verify_client");
    state = desk_app_selector_state(app, selector, &bytes);
    if (state == NULL || bytes != sizeof *state) return false;
    if (state->controls.valid == 0u) return false;
    memcpy(out_hash, state->controls.playbook_hash, WORK_HASH_BYTES);
    return true;
}

static bool desk_ctl_control_checks_needed(const desk_app *app, const desk_ctl_parsed *cfg) {
    uint8_t loaded[WORK_HASH_BYTES];
    if (cfg->control_checks_hdr.record_count == 0u) return false;
    if (!desk_ctl_control_loaded_hash(app, loaded)) return true;
    return memcmp(loaded, cfg->control_checks_hdr.playbook_hash, WORK_HASH_BYTES) != 0;
}

static bool desk_ctl_control_checks_push(desk_app *app, desk_ctl_state *ctl, bool *emitted) {
    const desk_ctl_parsed *cfg = &ctl->active_settings;
    const work_control_checks_loaded *header = &cfg->control_checks_hdr;
    uint32_t count = header->record_count;
    uint32_t tail_bytes;
    uint32_t total;
    evhost_input input;
    if (count == 0u || count > WORK_CONTROL_CHECKS_MAX) return false;
    tail_bytes = count * WORK_CONTROL_CHECK_BYTES;
    total = WORK_CONTROL_CHECKS_LOADED_BYTES + tail_bytes;
    if (sizeof ctl->pack_buf < total) return false;
    memcpy(ctl->pack_buf, header, sizeof *header);
    memcpy(ctl->pack_buf + sizeof *header, cfg->control_checks, tail_bytes);
    input = (evhost_input){.system = DESK_APP_SYSTEM, .kind = WORK_CONTROL_CHECKS_LOADED,
                           .len = total, .payload = ctl->pack_buf};
    *emitted = true;
    return evhost_push(&app->host, &input) == EVHOST_OK;
}

bool desk_ctl_control_checks_sync(desk_app *app, desk_ctl_state *ctl, bool *emitted) {
    if (app == NULL || ctl == NULL || emitted == NULL) return false;
    if (*emitted) return false;
    if (ctl->active_settings.has_playbook == 0u) return true;
    if (!desk_ctl_control_checks_needed(app, &ctl->active_settings)) return true;
    return desk_ctl_control_checks_push(app, ctl, emitted);
}
