#include "lib/fmt/relplan/src/relplan_internal.h"

static bool refuse_step(relplan_refusal *why, const relplan_step *step, relplan_reason reason, core_str_t word) {
    return relplan_refuse_at(why, reason, step->line, word);
}

static bool refuse_kind(relplan_refusal *why, const relplan_step *step, relplan_reason reason) {
    return refuse_step(why, step, reason, core_str_from_cstr(relplan_kind_word(step->kind)));
}

static bool switch_ok(const relplan_step *step, relplan_refusal *why) {
    if (step->kind == RELPLAN_SHADOW || step->kind == RELPLAN_COPY || step->kind == RELPLAN_ATTACH) {
        return refuse_kind(why, step, RELPLAN_NOT_FOR_A_SWITCH);
    }
    if (step->good) {
        return refuse_step(why, step, RELPLAN_NOT_FOR_A_SWITCH, core_str_from_cstr("good"));
    }
    if (step->answers != 0u) {
        return refuse_step(why, step, RELPLAN_NOT_FOR_A_SWITCH, core_str_from_cstr("answers"));
    }
    return true;
}

static bool order_ok(const relplan *plan, uint32_t place) {
    relplan_kind before = place == 0u ? RELPLAN_NO_KIND : plan->steps[place - 1u].kind;
    switch (plan->steps[place].kind) {
    case RELPLAN_SHADOW:
        return before == RELPLAN_NO_KIND;
    case RELPLAN_PERSON:
    case RELPLAN_COPY:
        return before == (plan->way == RELPLAN_SWITCH ? RELPLAN_NO_KIND : RELPLAN_SHADOW);
    case RELPLAN_SHARE:
        return before != RELPLAN_ALL && before != RELPLAN_ATTACH;
    case RELPLAN_ALL:
        return before == RELPLAN_SHARE;
    case RELPLAN_ATTACH:
        return before == RELPLAN_ALL;
    default:
        return false;
    }
}

static bool place_ok(const relplan *plan, uint32_t place, relplan_refusal *why) {
    const relplan_step *step = &plan->steps[place];
    if (order_ok(plan, place)) {
        return true;
    }
    relplan_kind before = place == 0u ? RELPLAN_NO_KIND : plan->steps[place - 1u].kind;
    if (step->kind == RELPLAN_ALL && before != RELPLAN_ALL && before != RELPLAN_ATTACH) {
        return refuse_kind(why, step, RELPLAN_NO_SHARE);
    }
    return refuse_kind(why, step, RELPLAN_OUT_OF_PLACE);
}

typedef struct share_state {
    uint32_t largest;
    bool seen_property;
} share_state;

static bool share_ok(const relplan_step *step, share_state *state, relplan_refusal *why) {
    if (step->property.len > 0u) {
        if (state->seen_property) {
            return refuse_step(why, step, RELPLAN_SECOND_PROPERTY, step->property);
        }
        state->seen_property = true;
    }
    if (step->parts != 0u) {
        if (step->parts <= state->largest) {
            return refuse_kind(why, step, RELPLAN_SHRINKS);
        }
        state->largest = step->parts;
    }
    return true;
}

static bool step_ok(const relplan *plan, uint32_t place, share_state *state, relplan_refusal *why) {
    const relplan_step *step = &plan->steps[place];
    if (plan->way == RELPLAN_SWITCH && !switch_ok(step, why)) {
        return false;
    }
    if (!place_ok(plan, place, why)) {
        return false;
    }
    if (step->kind != RELPLAN_SHARE && step->figure_count > 0u) {
        return refuse_step(why, step, RELPLAN_OUT_OF_PLACE, step->figures[0].name);
    }
    return step->kind != RELPLAN_SHARE || share_ok(step, state, why);
}

bool relplan_rules(const relplan *plan, relplan_refusal *why) {
    share_state state = {0};
    if (plan->count == 0u) {
        return relplan_refuse_at(why, RELPLAN_EMPTY, 0u, (core_str_t){0});
    }
    for (uint32_t place = 0; place < plan->count; place++) {
        if (!step_ok(plan, place, &state, why)) {
            return false;
        }
    }
    return true;
}
