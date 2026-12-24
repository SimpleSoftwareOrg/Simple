#include <stddef.h>

#include "apps/desk/ctl_cfg/desk_ctl_cfg_internal.h"
#include "systems/desk/work/verify_client_rules/verify_client_rules.h"

static bool desk_pb_refuse_landmark(const char *text, const playbook_screen_t *screen, desk_ctl_parse_err *err) {
    char reason[DESK_CTL_REASON_MAX] = {0};
    core_buf_t line;
    if (core_buf_init(&line, reason, sizeof reason)) {
        core_buf_put_str(&line, core_str_from_cstr(text));
        core_buf_put_str(&line, (core_str_t){screen->name, screen->name_len});
    }
    desk_ctl_set_err(err, 0u, reason);
    return false;
}

static bool desk_pb_landmark_step(const desk_ctl_parsed *parsed, uint16_t *out_step) {
    const void *steps = parsed->playbook_steps;
    ev_bytes tail = {.bytes = steps};
    verify_client_rules_landmark_scan scan;
    if (parsed->playbook_hdr.step_count > WORK_STEPS_MAX) return false;
    tail.len = (uint32_t)parsed->playbook_hdr.step_count * WORK_STEP_BYTES;
    scan = verify_client_rules_landmark_scan_playbook(&parsed->playbook_hdr, tail);
    if (scan.valid == 0u || scan.has_step == 0u) return false;
    *out_step = scan.step_index;
    return true;
}

bool desk_pb_landmark_is_checked(const playbook_t *book, const desk_ctl_parsed *out, desk_ctl_parse_err *err) {
    uint16_t step_index = 0u;
    uint8_t screen_index = 0u;
    const playbook_screen_t *landmark = &book->screens[book->landmark_screen];
    if (!desk_pb_landmark_step(out, &step_index)) return desk_pb_refuse_landmark("no step checks landmark: ", landmark, err);
    if (!desk_pb_step_screen_index(book, &book->steps[step_index], &screen_index)) {
        desk_ctl_set_err(err, 0u, "bad_playbook_screen");
        return false;
    }
    if (screen_index == book->landmark_screen) return true;
    return desk_pb_refuse_landmark("landmark check looks at: ", &book->screens[screen_index], err);
}

static bool desk_pb_step_has_picture(const desk_ctl_parsed *parsed, uint16_t step_index) {
    uint16_t count = parsed->screen_checks_hdr.record_count;
    for (uint16_t idx = 0u; idx < count && idx < WORK_SCREEN_CHECKS_MAX; idx++) {
        if (parsed->screen_checks[idx].step_index == step_index) return true;
    }
    return false;
}

const char *desk_pb_landmark_way(const desk_ctl_parsed *parsed) {
    uint16_t step_index = 0u;
    if (parsed == NULL || parsed->has_playbook == 0u) return "none";
    if (!desk_pb_landmark_step(parsed, &step_index)) return "none";
    if (desk_pb_step_has_picture(parsed, step_index)) return "picture";
    return "only a model can answer, without one the console stays locked";
}
