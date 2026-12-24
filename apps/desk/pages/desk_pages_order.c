#include "apps/desk/pages/desk_pages.h"
#include "lib/fmt/deskplan/address/deskaddress.h"

static bool desk_pages_starts_there(const deskplan_t *plan) {
    const deskplan_step_t *first = &plan->steps[0];
    if (first->kind != DESKPLAN_STEP_OPEN) {
        return false;
    }
    const deskplan_screen_t *screen = &plan->screens[first->target];
    core_str_t start = {plan->start.path, plan->start.path_len};
    core_str_t place = {screen->path, screen->path_len};
    return deskaddress_path_matches(start, place);
}

static desk_pages_where desk_pages_follows(const deskplan_step_t *before, const deskplan_step_t *step, bool typed) {
    if (typed && (step->kind == DESKPLAN_STEP_OPEN || step->kind == DESKPLAN_STEP_UPLOAD)) {
        return DESK_PAGES_LEFT_AFTER_TYPING;
    }
    if (step->kind == DESKPLAN_STEP_OPEN && before->kind != DESKPLAN_STEP_CLICK) {
        return DESK_PAGES_OPEN_WITHOUT_CLICK;
    }
    return DESK_PAGES_GOOD;
}

desk_pages_error desk_pages_order(const deskplan_t *plan) {
    bool typed = false;
    if (!desk_pages_starts_there(plan)) {
        return (desk_pages_error){DESK_PAGES_START_ELSEWHERE, 1u, 0u};
    }
    for (uint32_t idx = 1; idx < plan->step_count; idx++) {
        const deskplan_step_t *before = &plan->steps[idx - 1u];
        typed = typed || before->kind == DESKPLAN_STEP_TYPE;
        desk_pages_where where = desk_pages_follows(before, &plan->steps[idx], typed);
        if (where != DESK_PAGES_GOOD) {
            return (desk_pages_error){where, idx + 1u, 0u};
        }
    }
    return (desk_pages_error){DESK_PAGES_GOOD, 0u, 0u};
}
