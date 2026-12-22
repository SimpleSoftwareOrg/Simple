#include "lib/fmt/deskplan/address/deskaddress.h"
#include "lib/fmt/deskplan/names/desknames.h"
#include "lib/fmt/deskplan/src/deskplan_internal.h"

static core_str_t deskplan_ctrl_text(const deskplan_control_t *ctrl) {
    return (core_str_t){ctrl->text, ctrl->text_len};
}

static bool deskplan_check_clickable_twins(deskplan_parser_t *parser) {
    const deskplan_t *plan = parser->plan;
    for (uint8_t first = 0; first < plan->control_count; first++) {
        const deskplan_control_t *left = &plan->controls[first];
        for (uint32_t second = first + 1u; second < plan->control_count; second++) {
            const deskplan_control_t *right = &plan->controls[second];
            bool clickable = deskplan_is_clickable_ctrl(left->kind) && deskplan_is_clickable_ctrl(right->kind);
            if (clickable && desknames_same(deskplan_ctrl_text(left), deskplan_ctrl_text(right))) {
                parser->line_num = parser->ctrl_lines[second];
                return deskplan_fail(parser, DESKPLAN_REFUSED_DUPLICATE, 1u);
            }
        }
    }
    return true;
}

static bool deskplan_last_open(const deskplan_t *plan, uint8_t *screen_out) {
    bool found = false;
    for (uint8_t idx = 0; idx < plan->step_count; idx++) {
        if (plan->steps[idx].kind == DESKPLAN_STEP_OPEN) {
            found = true;
            *screen_out = plan->steps[idx].target;
        }
    }
    return found;
}

static bool deskplan_arrives_at_gate(const deskplan_t *plan) {
    const deskplan_screen_t *scr = &plan->screens[plan->gate.screen_index];
    uint8_t last_open = 0;
    if (deskplan_last_open(plan, &last_open)) {
        return last_open == plan->gate.screen_index;
    }
    return deskaddress_path_matches((core_str_t){plan->start.path, plan->start.path_len}, (core_str_t){scr->path, scr->path_len});
}

deskplan_rc deskplan_judge_name(const deskplan_t *plan, core_str_t name) {
    if (plan->gate.present != 0 && desknames_same(name, deskplan_ctrl_text(&plan->controls[plan->gate.control_index]))) {
        return DESKPLAN_REFUSED_GATE;
    }
    for (uint8_t idx = 0; idx < plan->forbidden_count; idx++) {
        if (desknames_same(name, (core_str_t){plan->forbidden[idx].text, plan->forbidden[idx].text_len})) {
            return DESKPLAN_REFUSED_FORBIDDEN;
        }
    }
    return DESKPLAN_OK;
}

static deskplan_rc deskplan_judge_step(const deskplan_t *plan, const deskplan_step_t *step) {
    if (!deskplan_step_has_ctrl(step->kind)) {
        return DESKPLAN_OK;
    }
    deskplan_rc reason = deskplan_judge_name(plan, deskplan_ctrl_text(&plan->controls[step->target]));
    if (reason != DESKPLAN_OK || step->kind != DESKPLAN_STEP_SELECT) {
        return reason;
    }
    return deskplan_judge_name(plan, (core_str_t){step->text, step->text_len});
}

static bool deskplan_check_steps(deskplan_parser_t *parser) {
    for (uint8_t idx = 0; idx < parser->plan->step_count; idx++) {
        deskplan_rc reason = deskplan_judge_step(parser->plan, &parser->plan->steps[idx]);
        if (reason != DESKPLAN_OK) {
            return deskplan_fail(parser, reason, 1u);
        }
    }
    return true;
}

static bool deskplan_screen_shows(const deskplan_t *plan, const deskplan_screen_t *scr, core_str_t name) {
    for (uint8_t idx = 0; idx < scr->control_count; idx++) {
        const deskplan_control_t *ctrl = &plan->controls[scr->controls[idx]];
        if (deskplan_is_clickable_ctrl(ctrl->kind) && desknames_same(deskplan_ctrl_text(ctrl), name)) {
            return true;
        }
    }
    return false;
}

static bool deskplan_check_gate_screen(deskplan_parser_t *parser) {
    const deskplan_t *plan = parser->plan;
    if (plan->gate.present == 0) {
        return true;
    }
    const deskplan_screen_t *scr = &plan->screens[plan->gate.screen_index];
    core_str_t name = deskplan_ctrl_text(&plan->controls[plan->gate.control_index]);
    if (!deskplan_screen_shows(plan, scr, name) || !deskplan_arrives_at_gate(plan)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_GATE, 1u);
    }
    return true;
}

static bool deskplan_visits_before_gate(const deskplan_t *plan, uint8_t screen_idx) {
    if (plan->gate.present != 0 && plan->gate.screen_index == screen_idx) {
        return true;
    }
    for (uint8_t idx = 0; idx < plan->step_count; idx++) {
        if (plan->steps[idx].kind == DESKPLAN_STEP_OPEN && plan->steps[idx].target == screen_idx) {
            return true;
        }
    }
    return false;
}

static bool deskplan_forbidden_seen(const deskplan_t *plan, core_str_t name) {
    for (uint8_t idx = 0; idx < plan->screen_count; idx++) {
        if (deskplan_visits_before_gate(plan, idx) && deskplan_screen_shows(plan, &plan->screens[idx], name)) {
            return true;
        }
    }
    return false;
}

static bool deskplan_check_forbidden(deskplan_parser_t *parser) {
    const deskplan_t *plan = parser->plan;
    for (uint8_t idx = 0; idx < plan->forbidden_count; idx++) {
        core_str_t name = {plan->forbidden[idx].text, plan->forbidden[idx].text_len};
        bool is_gate = deskplan_judge_name(plan, name) == DESKPLAN_REFUSED_GATE;
        if (is_gate || !deskplan_forbidden_seen(plan, name)) {
            parser->line_num = parser->forbidden_line + idx;
            return deskplan_fail(parser, DESKPLAN_REFUSED_FORBIDDEN, 1u);
        }
    }
    return true;
}

bool deskplan_has_compare(const deskplan_t *plan, uint8_t ctrl_idx, uint8_t field) {
    for (uint8_t idx = 0; idx < plan->compare_count; idx++) {
        if (plan->compares[idx].control_index == ctrl_idx && plan->compares[idx].field_kind == field) {
            return true;
        }
    }
    return false;
}

static bool deskplan_has_type(const deskplan_t *plan, uint8_t ctrl_idx, uint8_t field) {
    for (uint8_t idx = 0; idx < plan->step_count; idx++) {
        const deskplan_step_t *step = &plan->steps[idx];
        if (step->kind == DESKPLAN_STEP_TYPE && step->target == ctrl_idx && step->arg == field) {
            return true;
        }
    }
    return false;
}

static bool deskplan_check_compares(deskplan_parser_t *parser) {
    const deskplan_t *plan = parser->plan;
    for (uint8_t idx = 0; idx < plan->step_count; idx++) {
        const deskplan_step_t *step = &plan->steps[idx];
        if (step->kind == DESKPLAN_STEP_TYPE && !deskplan_has_compare(plan, step->target, step->arg)) {
            return deskplan_fail(parser, DESKPLAN_REFUSED_COMPARE, 1u);
        }
    }
    for (uint8_t idx = 0; idx < plan->compare_count; idx++) {
        if (!deskplan_has_type(plan, plan->compares[idx].control_index, plan->compares[idx].field_kind)) {
            return deskplan_fail(parser, DESKPLAN_REFUSED_COMPARE, 1u);
        }
    }
    return true;
}

static bool deskplan_check_unused(deskplan_parser_t *parser) {
    for (uint8_t idx = 0; idx < parser->plan->control_count; idx++) {
        if ((parser->ctrl_used & ((uint64_t)1u << idx)) == 0u) {
            parser->line_num = parser->ctrl_lines[idx];
            return deskplan_fail(parser, DESKPLAN_REFUSED_UNUSED, 1u);
        }
    }
    for (uint8_t idx = 0; idx < parser->plan->screen_count; idx++) {
        if ((parser->screen_used & (1u << idx)) == 0u) {
            parser->line_num = parser->screen_lines[idx];
            return deskplan_fail(parser, DESKPLAN_REFUSED_UNUSED, 1u);
        }
    }
    return true;
}

static bool deskplan_check_money_req(deskplan_parser_t *parser) {
    const deskplan_t *plan = parser->plan;
    bool complete = plan->money.present != 0 && plan->money.limit_approved != 0;
    bool fits = deskplan_is_money_job(plan->job) ? complete : plan->money.present == 0;
    return fits || deskplan_fail(parser, DESKPLAN_REFUSED_MONEY, 1u);
}

static bool deskplan_check_job_requirements(deskplan_parser_t *parser) {
    const deskplan_t *plan = parser->plan;
    if (!deskplan_check_money_req(parser)) {
        return false;
    }
    if (plan->job == DESKPLAN_JOB_PREPARE && plan->forbidden_count == 0) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_FORBIDDEN, 1u);
    }
    if (deskplan_job_needs_gate(plan->job) != (plan->gate.present != 0)) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_GATE, 1u);
    }
    if (deskplan_job_needs_readback(plan->job) && plan->readback_count == 0) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_ORDER, 1u);
    }
    return true;
}

bool deskplan_check_plan(deskplan_parser_t *parser) {
    if (parser->plan->step_count == 0 || parser->phase < DESKPLAN_PHASE_STEP) {
        return deskplan_fail(parser, DESKPLAN_REFUSED_ORDER, 1u);
    }
    if (!deskplan_check_job_requirements(parser) || !deskplan_check_clickable_twins(parser)) {
        return false;
    }
    if (!deskplan_check_gate_screen(parser) || !deskplan_check_steps(parser) || !deskplan_check_forbidden(parser)) {
        return false;
    }
    if (!deskplan_check_compares(parser) || !deskplan_check_unused(parser)) {
        return false;
    }
    parser->phase = DESKPLAN_PHASE_DONE;
    return true;
}
