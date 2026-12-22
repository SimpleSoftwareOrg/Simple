#include <string.h>

#include "apps/desk/ctl_cfg/desk_ctl_cfg.h"

typedef struct desk_pb_control_target {
    desk_ctl_parsed *out;
    desk_ctl_parse_err *err;
} desk_pb_control_target;

static bool desk_pb_control_has_lookup(const playbook_control_t *control) {
    if (control->has_crop != 0u) return true;
    return control->fallback_qid == PLAYBOOK_QID_LOCATE_CONTROL;
}

static void desk_pb_fill_crop_fields(const playbook_control_t *control, work_control_check *record) {
    if (control->has_crop == 0u) return;
    record->has_crop = 1u;
    record->tol_pct = control->crop_tol;
    record->delta = control->crop_delta;
    memcpy(record->crop_hash, control->crop_hash, WORK_HASH_BYTES);
}

static bool desk_pb_fill_label_fields(const playbook_control_t *control, work_control_check *record) {
    uint8_t label_len = control->label_len;
    if (control->fallback_qid != PLAYBOOK_QID_LOCATE_CONTROL) return true;
    if (label_len == 0u || label_len > WORK_CONTROL_LABEL_BYTES) return false;
    record->fallback_qid = WORK_QID_LOCATE_CONTROL;
    record->label_len = label_len;
    memcpy(record->label, control->label, label_len);
    return true;
}

static bool desk_pb_fill_control_record(const playbook_control_t *control, uint16_t step_index,
                                        work_control_check *record) {
    memset(record, 0, sizeof *record);
    record->step_index = step_index;
    record->left = control->region.pos_x;
    record->top = control->region.pos_y;
    record->width = control->region.width;
    record->height = control->region.height;
    if (control->has_crop != 0u && control->crop_tol > PLAYBOOK_CROP_TOL_MAX) return false;
    desk_pb_fill_crop_fields(control, record);
    return desk_pb_fill_label_fields(control, record);
}

static bool desk_pb_add_control_check(const playbook_control_t *control, uint16_t step_index,
                                      uint32_t error_line, desk_pb_control_target target) {
    uint32_t count = target.out->control_checks_hdr.record_count;
    if (count >= WORK_CONTROL_CHECKS_MAX) {
        desk_ctl_set_err(target.err, error_line, "control_check_list_full");
        return false;
    }
    if (!desk_pb_fill_control_record(control, step_index, &target.out->control_checks[count])) {
        desk_ctl_set_err(target.err, error_line, "bad_playbook_control");
        return false;
    }
    target.out->control_checks_hdr.record_count = desk_ctl_u16_from_u32(count + 1u);
    target.out->playbook_steps[step_index].flags |= WORK_STEP_FLAG_LOCATE;
    return true;
}

static bool desk_pb_control_step(const playbook_t *book, const playbook_step_t *step,
                                 uint16_t step_index, desk_pb_control_target target) {
    const playbook_control_t *control;
    if (step->kind != PLAYBOOK_STEP_MOVE) return true;
    if (step->arg_index >= book->control_count) {
        desk_ctl_set_err(target.err, step->seq, "bad_playbook_control");
        return false;
    }
    control = &book->controls[step->arg_index];
    if (!desk_pb_control_has_lookup(control)) return true;
    return desk_pb_add_control_check(control, step_index, step->seq, target);
}

bool desk_pb_fill_control_checks(const playbook_t *book, const uint8_t playbook_hash[WORK_HASH_BYTES],
                                 desk_ctl_parsed *out, desk_ctl_parse_err *err) {
    desk_pb_control_target target;
    if (book == NULL || playbook_hash == NULL || out == NULL) return false;
    if (book->step_count > PLAYBOOK_STEPS_MAX || book->step_count > WORK_STEPS_MAX ||
        book->control_count > PLAYBOOK_CONTROLS_MAX) return false;
    memset(&out->control_checks_hdr, 0, sizeof out->control_checks_hdr);
    memcpy(out->control_checks_hdr.playbook_hash, playbook_hash, WORK_HASH_BYTES);
    target = (desk_pb_control_target){.out = out, .err = err};
    for (uint16_t idx = 0u; idx < book->step_count; idx++) {
        if (!desk_pb_control_step(book, &book->steps[idx], idx, target)) return false;
    }
    return true;
}
