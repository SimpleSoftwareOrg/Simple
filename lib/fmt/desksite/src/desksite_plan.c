#include "lib/fmt/deskplan/address/deskaddress.h"
#include "lib/fmt/desksite/src/desksite_internal.h"

static bool desksite_covered(const desksite_t *site, core_str_t host, bool own_only) {
    for (uint32_t idx = 0; idx < site->host_count; idx++) {
        bool counts = !own_only || site->hosts[idx].use == DESKSITE_USE_SITE;
        if (counts && desksite_host_covers(desksite_host_str(&site->hosts[idx]), host)) {
            return true;
        }
    }
    return false;
}

bool desksite_lists_host(const desksite_t *site, core_str_t host) {
    size_t bad_at = 0;
    if (site == NULL || deskaddress_host(host, &bad_at) != DESKADDRESS_GOOD) {
        return false;
    }
    return desksite_covered(site, host, false);
}

static desksite_rc desksite_say(desksite_finding_t *finding, desksite_rc reason, uint32_t place) {
    *finding = (desksite_finding_t){reason, place};
    return reason;
}

static desksite_rc desksite_check_hosts(const desksite_t *site, const deskplan_t *plan, desksite_finding_t *finding) {
    for (uint32_t idx = 0; idx < plan->host_count; idx++) {
        if (!desksite_covered(site, (core_str_t){plan->hosts[idx].pattern, plan->hosts[idx].len}, false)) {
            return desksite_say(finding, DESKSITE_PLAN_HOST, idx);
        }
    }
    for (uint32_t idx = 0; idx < plan->frame_host_count; idx++) {
        if (!desksite_covered(site, (core_str_t){plan->frame_hosts[idx].pattern, plan->frame_hosts[idx].len}, false)) {
            return desksite_say(finding, DESKSITE_PLAN_HOST, plan->host_count + idx);
        }
    }
    return DESKSITE_OK;
}

static desksite_rc desksite_check_paths(const desksite_t *site, const deskplan_t *plan, desksite_finding_t *finding) {
    core_str_t start_host = {plan->start.host, plan->start.host_len};
    core_str_t start_path = {plan->start.path, plan->start.path_len};
    if (!desksite_covered(site, start_host, true) || desksite_judge_path(site, start_path) != DESKSITE_PATH_ALLOWED) {
        return desksite_say(finding, DESKSITE_PLAN_START, 0);
    }
    for (uint32_t idx = 0; idx < plan->screen_count; idx++) {
        core_str_t path = {plan->screens[idx].path, plan->screens[idx].path_len};
        if (desksite_judge_path(site, path) != DESKSITE_PATH_ALLOWED || desksite_path_holds_never(site, path)) {
            return desksite_say(finding, DESKSITE_PLAN_PATH, idx);
        }
    }
    return DESKSITE_OK;
}

static bool desksite_control_forbidden(const desksite_t *site, const deskplan_t *plan, uint8_t control) {
    core_str_t name = {plan->controls[control].text, plan->controls[control].text_len};
    return desksite_name_listed(site->forbidden, site->forbidden_count, name);
}

static bool desksite_step_uses_control(const deskplan_step_t *step) {
    return step->kind != DESKPLAN_STEP_OPEN && step->kind != DESKPLAN_STEP_KEY &&
           step->kind != DESKPLAN_STEP_WAIT;
}

static bool desksite_step_forbidden(const desksite_t *site, const deskplan_t *plan, const deskplan_step_t *step) {
    if (!desksite_step_uses_control(step)) {
        return false;
    }
    if (desksite_control_forbidden(site, plan, step->target)) {
        return true;
    }
    bool selects = step->kind == DESKPLAN_STEP_SELECT;
    return selects && desksite_name_listed(site->forbidden, site->forbidden_count, (core_str_t){step->text, step->text_len});
}

static desksite_rc desksite_check_forbidden(const desksite_t *site, const deskplan_t *plan, desksite_finding_t *finding) {
    for (uint32_t idx = 0; idx < plan->forbidden_count; idx++) {
        core_str_t name = {plan->forbidden[idx].text, plan->forbidden[idx].text_len};
        if (!desksite_name_listed(site->forbidden, site->forbidden_count, name)) {
            return desksite_say(finding, DESKSITE_PLAN_FORBIDDEN, idx);
        }
    }
    for (uint32_t idx = 0; idx < plan->step_count; idx++) {
        if (desksite_step_forbidden(site, plan, &plan->steps[idx])) {
            return desksite_say(finding, DESKSITE_PLAN_FORBIDDEN, plan->forbidden_count + idx);
        }
    }
    if (plan->gate.present != 0u && desksite_control_forbidden(site, plan, plan->gate.control_index)) {
        return desksite_say(finding, DESKSITE_PLAN_FORBIDDEN, plan->forbidden_count + plan->step_count);
    }
    return DESKSITE_OK;
}

static bool desksite_form_stays(const desksite_t *site, core_str_t path) {
    for (uint32_t idx = 0; idx < site->form_count; idx++) {
        if (core_str_eq(desksite_path_str(&site->forms[idx]), path)) {
            return site->forms[idx].focus == DESKSITE_FOCUS_STAYS;
        }
    }
    return false;
}

static bool desksite_step_fills(const deskplan_step_t *step) {
    return step->kind == DESKPLAN_STEP_TYPE || step->kind == DESKPLAN_STEP_SELECT ||
           step->kind == DESKPLAN_STEP_CHECK || step->kind == DESKPLAN_STEP_UPLOAD ||
           step->kind == DESKPLAN_STEP_KEY;
}

static desksite_rc desksite_check_forms(const desksite_t *site, const deskplan_t *plan, desksite_finding_t *finding) {
    core_str_t path = {plan->start.path, plan->start.path_len};
    for (uint32_t idx = 0; idx < plan->step_count; idx++) {
        const deskplan_step_t *step = &plan->steps[idx];
        if (step->kind == DESKPLAN_STEP_OPEN) {
            path = (core_str_t){plan->screens[step->target].path, plan->screens[step->target].path_len};
        }
        if (desksite_step_fills(step) && !desksite_form_stays(site, path)) {
            return desksite_say(finding, DESKSITE_PLAN_FORM, idx);
        }
    }
    return DESKSITE_OK;
}

desksite_rc desksite_check_plan(const desksite_t *site, const deskplan_t *plan, desksite_finding_t *finding) {
    if (finding == NULL) {
        return DESKSITE_BAD_ARG;
    }
    if (site == NULL || plan == NULL || site->format_ver == 0 || plan->format_ver == 0) {
        return desksite_say(finding, DESKSITE_BAD_ARG, 0);
    }
    *finding = (desksite_finding_t){DESKSITE_OK, 0};
    desksite_rc reason = desksite_check_hosts(site, plan, finding);
    if (reason == DESKSITE_OK) {
        reason = desksite_check_paths(site, plan, finding);
    }
    if (reason == DESKSITE_OK) {
        reason = desksite_check_forbidden(site, plan, finding);
    }
    return reason == DESKSITE_OK ? desksite_check_forms(site, plan, finding) : reason;
}
