#include <string.h>

#include "lib/fmt/relplan/src/relplan_internal.h"

static bool begins_unseen(relplan_kind kind) {
    return kind == RELPLAN_SHADOW || kind == RELPLAN_PERSON || kind == RELPLAN_COPY;
}

static relplan_wait behind_a_share(const relplan *plan, relplan_kind kind, const relplan_step *before) {
    if (kind == RELPLAN_SHARE) {
        return RELPLAN_WAITS_NO;
    }
    if (kind == RELPLAN_ALL && plan->way == RELPLAN_FILE && before->good && before->wait_s >= RELPLAN_DAY_S) {
        return RELPLAN_WAITS_UNLESS_GOOD;
    }
    return RELPLAN_WAITS_YES;
}

relplan_wait relplan_waits(const relplan *plan, uint32_t place) {
    if (plan == NULL || place >= plan->count) {
        return RELPLAN_WAITS_YES;
    }
    const relplan_step *before = place == 0u ? NULL : &plan->steps[place - 1u];
    if (before != NULL && before->yes) {
        return RELPLAN_WAITS_YES;
    }
    if (begins_unseen(plan->steps[place].kind)) {
        return RELPLAN_WAITS_NO;
    }
    if (before == NULL || before->kind != RELPLAN_SHARE) {
        return RELPLAN_WAITS_YES;
    }
    return behind_a_share(plan, plan->steps[place].kind, before);
}

static bool fit_step(const relplan_step *step, bool has_reason, bool *seen, relplan_refusal *why) {
    relplan_kind wanted = has_reason ? RELPLAN_COPY : RELPLAN_PERSON;
    relplan_kind other = has_reason ? RELPLAN_PERSON : RELPLAN_COPY;
    core_str_t word = core_str_from_cstr(relplan_kind_word(step->kind));
    if (step->kind == other) {
        return relplan_refuse_at(why, has_reason ? RELPLAN_NOT_FOR_ONE_PERSON : RELPLAN_NO_REASON, step->line, word);
    }
    *seen = *seen || step->kind == wanted;
    if ((step->kind == RELPLAN_SHARE || step->kind == RELPLAN_ALL) && !*seen) {
        return relplan_refuse_at(why, has_reason ? RELPLAN_NO_COPY : RELPLAN_NO_PERSON, step->line, word);
    }
    return true;
}

bool relplan_fits(const relplan *plan, core_str_t reason, relplan_refusal *why) {
    if (why != NULL) {
        memset(why, 0, sizeof *why);
    }
    if (plan == NULL || why == NULL || relplan_bad_text(reason)) {
        return relplan_refuse_at(why, RELPLAN_BAD_ARGUMENT, 0u, (core_str_t){0});
    }
    bool has_reason = reason.len > 0u;
    bool seen = false;
    for (uint32_t place = 0; place < plan->count; place++) {
        if (!fit_step(&plan->steps[place], has_reason, &seen, why)) {
            return false;
        }
    }
    return true;
}

static bool name_listed(const relplan_names *names, core_str_t wanted) {
    for (uint32_t place = 0; place < names->count; place++) {
        if (core_str_eq(names->names[place], wanted)) {
            return true;
        }
    }
    return false;
}

static bool check_step_figures(const relplan_step *step, const relplan_names *names, relplan_refusal *why) {
    for (uint32_t place = 0; place < step->figure_count; place++) {
        core_str_t name = step->figures[place].name;
        if (!name_listed(names, name)) {
            return relplan_refuse_at(why, RELPLAN_UNKNOWN_FIGURE, step->line, name);
        }
    }
    return true;
}

bool relplan_check(const relplan *plan, const relplan_names *names, relplan_refusal *why) {
    if (why != NULL) {
        memset(why, 0, sizeof *why);
    }
    if (plan == NULL || names == NULL || why == NULL || (names->names == NULL && names->count > 0u)) {
        return relplan_refuse_at(why, RELPLAN_BAD_ARGUMENT, 0u, (core_str_t){0});
    }
    for (uint32_t place = 0; place < plan->count; place++) {
        if (!check_step_figures(&plan->steps[place], names, why)) {
            return false;
        }
    }
    return true;
}
