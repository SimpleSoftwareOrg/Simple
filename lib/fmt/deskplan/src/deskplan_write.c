#include <string.h>

#include "lib/fmt/deskplan/src/deskplan_internal.h"

static void deskplan_put_lit(core_buf_t *out, const char *text) {
    core_buf_put_str(out, core_str_from_cstr(text));
}

static void deskplan_put_quoted(core_buf_t *out, const char *text, uint8_t len) {
    core_buf_put_char(out, '"');
    core_buf_put(out, text, len);
    core_buf_put_char(out, '"');
}

static bool deskplan_count_ok(uint8_t count, uint8_t limit) {
    return count > 0 && count <= limit;
}

static bool deskplan_counts_valid(const deskplan_t *plan) {
    if (!deskplan_count_ok(plan->host_count, DESKPLAN_HOSTS_MAX) ||
        !deskplan_count_ok(plan->control_count, DESKPLAN_CONTROLS_MAX) ||
        plan->frame_host_count > DESKPLAN_FRAME_HOSTS_MAX || plan->forbidden_count > DESKPLAN_FORBIDDEN_MAX) {
        return false;
    }
    if (!deskplan_count_ok(plan->screen_count, DESKPLAN_SCREENS_MAX) ||
        !deskplan_count_ok(plan->step_count, DESKPLAN_STEPS_MAX)) {
        return false;
    }
    return plan->compare_count <= DESKPLAN_COMPARES_MAX && plan->readback_count <= DESKPLAN_READBACKS_MAX;
}

static bool deskplan_header_valid(const deskplan_t *plan) {
    if (plan->format_ver != DESKPLAN_FORMAT_VER || plan->job >= DESKPLAN_JOB_COUNT) {
        return false;
    }
    if (plan->name_len < DESKPLAN_NAME_MIN || plan->name_len > DESKPLAN_NAME_MAX) {
        return false;
    }
    return deskplan_counts_valid(plan);
}

static bool deskplan_write_hosts(const deskplan_host_t *hosts, uint8_t count, bool frames, core_buf_t *out) {
    for (uint8_t idx = 0; idx < count; idx++) {
        if (hosts[idx].len < DESKPLAN_HOST_MIN || hosts[idx].len > DESKPLAN_HOST_MAX) {
            return false;
        }
        deskplan_put_lit(out, frames ? "frame_host \"" : "host ");
        core_buf_put(out, hosts[idx].pattern, hosts[idx].len);
        deskplan_put_lit(out, frames ? "\"\n" : "\n");
    }
    return true;
}

static bool deskplan_write_head(const deskplan_t *plan, core_buf_t *out) {
    const char *job = deskplan_job_name(plan->job);
    if (job == NULL) {
        return false;
    }
    deskplan_put_lit(out, "deskplan ");
    core_buf_put(out, plan->name, plan->name_len);
    core_buf_put_char(out, ' ');
    deskplan_put_lit(out, job);
    core_buf_put_char(out, ' ');
    core_buf_put_u64(out, plan->format_ver);
    core_buf_put_char(out, '\n');
    return deskplan_write_hosts(plan->hosts, plan->host_count, false, out) &&
           deskplan_write_hosts(plan->frame_hosts, plan->frame_host_count, true, out);
}

static bool deskplan_write_start(const deskplan_t *plan, core_buf_t *out) {
    const char *scheme = deskplan_scheme_name(plan->start.scheme);
    if (scheme == NULL || plan->start.host_len < DESKPLAN_HOST_MIN ||
        plan->start.host_len > DESKPLAN_HOST_MAX || plan->start.path_len == 0 ||
        plan->start.path_len > DESKPLAN_PATH_MAX) {
        return false;
    }
    deskplan_put_lit(out, "start ");
    deskplan_put_lit(out, scheme);
    core_buf_put(out, plan->start.host, plan->start.host_len);
    core_buf_put(out, plan->start.path, plan->start.path_len);
    core_buf_put_char(out, '\n');
    return true;
}

static bool deskplan_write_start_signed(const deskplan_t *plan, core_buf_t *out) {
    const char *kind = deskplan_ctrl_kind_name(plan->signed_in.kind);
    if (!deskplan_write_start(plan, out) || kind == NULL ||
        plan->signed_in.text_len < DESKPLAN_TEXT_MIN || plan->signed_in.text_len > DESKPLAN_TEXT_MAX) {
        return false;
    }
    deskplan_put_lit(out, "signed_in ");
    deskplan_put_lit(out, kind);
    core_buf_put_char(out, ' ');
    deskplan_put_quoted(out, plan->signed_in.text, plan->signed_in.text_len);
    core_buf_put_char(out, '\n');
    return true;
}

static bool deskplan_write_controls(const deskplan_t *plan, core_buf_t *out) {
    for (uint8_t idx = 0; idx < plan->control_count; idx++) {
        const deskplan_control_t *ctrl = &plan->controls[idx];
        const char *kind = deskplan_ctrl_kind_name(ctrl->kind);
        if (kind == NULL || ctrl->name_len < DESKPLAN_NAME_MIN || ctrl->name_len > DESKPLAN_NAME_MAX ||
            ctrl->text_len < DESKPLAN_TEXT_MIN || ctrl->text_len > DESKPLAN_TEXT_MAX) {
            return false;
        }
        deskplan_put_lit(out, "control ");
        core_buf_put(out, ctrl->name, ctrl->name_len);
        core_buf_put_char(out, ' ');
        deskplan_put_lit(out, kind);
        core_buf_put_char(out, ' ');
        deskplan_put_quoted(out, ctrl->text, ctrl->text_len);
        core_buf_put_char(out, '\n');
    }
    return true;
}

static bool deskplan_write_forbidden(const deskplan_t *plan, core_buf_t *out) {
    for (uint8_t idx = 0; idx < plan->forbidden_count; idx++) {
        const deskplan_forbidden_t *item = &plan->forbidden[idx];
        if (item->text_len < DESKPLAN_TEXT_MIN || item->text_len > DESKPLAN_TEXT_MAX) {
            return false;
        }
        deskplan_put_lit(out, "forbidden ");
        deskplan_put_quoted(out, item->text, item->text_len);
        core_buf_put_char(out, '\n');
    }
    return true;
}

static bool deskplan_write_one_screen(const deskplan_t *plan, const deskplan_screen_t *scr, core_buf_t *out) {
    if (scr->name_len < DESKPLAN_NAME_MIN || scr->name_len > DESKPLAN_NAME_MAX ||
        scr->path_len == 0 || scr->path_len > DESKPLAN_PATH_MAX || scr->control_count > DESKPLAN_CONTROLS_MAX) {
        return false;
    }
    deskplan_put_lit(out, "screen ");
    core_buf_put(out, scr->name, scr->name_len);
    core_buf_put_char(out, ' ');
    core_buf_put(out, scr->path, scr->path_len);
    for (uint8_t idx = 0; idx < scr->control_count; idx++) {
        uint8_t ctrl_idx = scr->controls[idx];
        if (ctrl_idx >= plan->control_count) {
            return false;
        }
        core_buf_put_char(out, ' ');
        core_buf_put(out, plan->controls[ctrl_idx].name, plan->controls[ctrl_idx].name_len);
    }
    core_buf_put_char(out, '\n');
    return true;
}

static bool deskplan_write_step_open(const deskplan_t *plan, const deskplan_step_t *step, core_buf_t *out) {
    if (step->target >= plan->screen_count || step->wait_ms > DESKPLAN_WAIT_MAX) {
        return false;
    }
    core_buf_put(out, plan->screens[step->target].name, plan->screens[step->target].name_len);
    core_buf_put_char(out, ' ');
    core_buf_put_u64(out, step->wait_ms);
    return true;
}

static bool deskplan_write_step_tail(const deskplan_t *plan, const deskplan_step_t *step, core_buf_t *out) {
    if (step->kind == DESKPLAN_STEP_OPEN) {
        return deskplan_write_step_open(plan, step, out);
    }
    if (step->kind == DESKPLAN_STEP_WAIT) {
        if (step->wait_ms > DESKPLAN_WAIT_MAX) {
            return false;
        }
        core_buf_put_u64(out, step->wait_ms);
        return true;
    }
    const char *key = deskplan_key_name(step->arg);
    if (step->kind != DESKPLAN_STEP_KEY || key == NULL) {
        return false;
    }
    deskplan_put_lit(out, key);
    return true;
}

static bool deskplan_write_step_upload(const deskplan_step_t *step, core_buf_t *out) {
    const char *slot = deskplan_media_name(step->arg);
    if (slot == NULL || step->text_len < DESKPLAN_TEXT_MIN || step->text_len > DESKPLAN_TEXT_MAX) {
        return false;
    }
    core_buf_put_char(out, ' ');
    deskplan_put_lit(out, slot);
    core_buf_put_char(out, ' ');
    deskplan_put_quoted(out, step->text, step->text_len);
    return true;
}

static bool deskplan_write_step_select(const deskplan_step_t *step, core_buf_t *out) {
    if (step->text_len < DESKPLAN_TEXT_MIN || step->text_len > DESKPLAN_TEXT_MAX) {
        return false;
    }
    core_buf_put_char(out, ' ');
    deskplan_put_quoted(out, step->text, step->text_len);
    return true;
}

static bool deskplan_write_step_extra(const deskplan_step_t *step, core_buf_t *out) {
    if (step->kind == DESKPLAN_STEP_TYPE) {
        const char *field = deskplan_field_name(step->arg);
        if (field == NULL) {
            return false;
        }
        core_buf_put_char(out, ' ');
        deskplan_put_lit(out, field);
        return true;
    }
    if (step->kind == DESKPLAN_STEP_UPLOAD) {
        return deskplan_write_step_upload(step, out);
    }
    if (step->kind == DESKPLAN_STEP_SELECT) {
        return deskplan_write_step_select(step, out);
    }
    return true;
}

static bool deskplan_write_step_ctrl(const deskplan_t *plan, const deskplan_step_t *step, core_buf_t *out) {
    if (step->target >= plan->control_count) {
        return false;
    }
    core_buf_put(out, plan->controls[step->target].name, plan->controls[step->target].name_len);
    return deskplan_write_step_extra(step, out);
}

static bool deskplan_write_steps(const deskplan_t *plan, core_buf_t *out) {
    for (uint8_t idx = 0; idx < plan->step_count; idx++) {
        const deskplan_step_t *step = &plan->steps[idx];
        const char *kind = deskplan_step_name(step->kind);
        if (kind == NULL) {
            return false;
        }
        deskplan_put_lit(out, "step ");
        deskplan_put_lit(out, kind);
        core_buf_put_char(out, ' ');
        bool written = (step->kind == DESKPLAN_STEP_OPEN || step->kind == DESKPLAN_STEP_WAIT || step->kind == DESKPLAN_STEP_KEY)
                           ? deskplan_write_step_tail(plan, step, out)
                           : deskplan_write_step_ctrl(plan, step, out);
        if (!written) {
            return false;
        }
        core_buf_put_char(out, '\n');
    }
    return true;
}

static bool deskplan_write_money(const deskplan_t *plan, core_buf_t *out) {
    if (plan->money.present == 0) {
        return true;
    }
    const char *kind = deskplan_ctrl_kind_name(plan->money.kind);
    if (kind == NULL || plan->money.limit_approved == 0 || plan->money.name_len < DESKPLAN_NAME_MIN ||
        plan->money.name_len > DESKPLAN_NAME_MAX || plan->money.text_len < DESKPLAN_TEXT_MIN ||
        plan->money.text_len > DESKPLAN_TEXT_MAX) {
        return false;
    }
    deskplan_put_lit(out, "money ");
    core_buf_put(out, plan->money.name, plan->money.name_len);
    core_buf_put_char(out, ' ');
    deskplan_put_lit(out, kind);
    core_buf_put_char(out, ' ');
    deskplan_put_quoted(out, plan->money.text, plan->money.text_len);
    deskplan_put_lit(out, "\nmoney limit approved\n");
    return true;
}

static bool deskplan_write_compares_money(const deskplan_t *plan, core_buf_t *out) {
    for (uint8_t idx = 0; idx < plan->compare_count; idx++) {
        const deskplan_compare_t *cmp = &plan->compares[idx];
        const char *field = deskplan_field_name(cmp->field_kind);
        if (cmp->control_index >= plan->control_count || field == NULL) {
            return false;
        }
        deskplan_put_lit(out, "compare ");
        core_buf_put(out, plan->controls[cmp->control_index].name, plan->controls[cmp->control_index].name_len);
        core_buf_put_char(out, ' ');
        deskplan_put_lit(out, field);
        core_buf_put_char(out, '\n');
    }
    return deskplan_write_money(plan, out);
}

static bool deskplan_write_gate(const deskplan_t *plan, core_buf_t *out) {
    if (plan->gate.present == 0) {
        return true;
    }
    if (plan->gate.control_index >= plan->control_count || plan->gate.screen_index >= plan->screen_count ||
        plan->gate.wait_ms > DESKPLAN_WAIT_MAX) {
        return false;
    }
    deskplan_put_lit(out, "gate ");
    core_buf_put(out, plan->controls[plan->gate.control_index].name, plan->controls[plan->gate.control_index].name_len);
    core_buf_put_char(out, ' ');
    core_buf_put(out, plan->screens[plan->gate.screen_index].name, plan->screens[plan->gate.screen_index].name_len);
    core_buf_put_char(out, ' ');
    core_buf_put_u64(out, plan->gate.wait_ms);
    core_buf_put_char(out, '\n');
    return true;
}

static bool deskplan_write_gate_readbacks(const deskplan_t *plan, core_buf_t *out) {
    if (!deskplan_write_gate(plan, out)) {
        return false;
    }
    for (uint8_t idx = 0; idx < plan->readback_count; idx++) {
        const deskplan_readback_t *item = &plan->readbacks[idx];
        if (item->screen_index >= plan->screen_count || item->control_index >= plan->control_count) {
            return false;
        }
        deskplan_put_lit(out, "readback ");
        core_buf_put(out, plan->screens[item->screen_index].name, plan->screens[item->screen_index].name_len);
        core_buf_put_char(out, ' ');
        core_buf_put(out, plan->controls[item->control_index].name, plan->controls[item->control_index].name_len);
        core_buf_put_char(out, '\n');
    }
    return true;
}

static bool deskplan_write_screens(const deskplan_t *plan, core_buf_t *out) {
    for (uint8_t idx = 0; idx < plan->screen_count; idx++) {
        if (!deskplan_write_one_screen(plan, &plan->screens[idx], out)) {
            return false;
        }
    }
    return true;
}

static bool deskplan_write_sections(const deskplan_t *plan, core_buf_t *out) {
    return deskplan_write_head(plan, out) && deskplan_write_start_signed(plan, out) &&
           deskplan_write_controls(plan, out) && deskplan_write_forbidden(plan, out) &&
           deskplan_write_screens(plan, out) && deskplan_write_steps(plan, out) &&
           deskplan_write_compares_money(plan, out) && deskplan_write_gate_readbacks(plan, out);
}

deskplan_rc deskplan_write(const deskplan_t *plan, core_buf_t *out) {
    if (plan == NULL || out == NULL || !deskplan_header_valid(plan)) {
        return DESKPLAN_REFUSED_ARG;
    }
    if (!deskplan_write_sections(plan, out)) {
        return DESKPLAN_REFUSED_ARG;
    }
    return core_buf_overflow(out) ? DESKPLAN_REFUSED_BOUND : DESKPLAN_OK;
}
