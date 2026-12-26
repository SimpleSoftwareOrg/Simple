#include "lib/ds/faultbook/tests/faultbook_model.h"

#include <stdbool.h>
#include <stdint.h>

enum { RECENT = 6, PLACES = 8, OWN_PLACES = 4, ANSWERS = 16, CHECKS = 4, ENDS = 8, WRITERS = 4, RARELY = 16, SEEN = 16, MOMENTS = 4, WEIGHTS = 64 };

static const uint64_t QUARTER_US = 21600000000;

static const uint8_t weights[] = {
    [FAULTBOOK_OPENED] = 6,
    [FAULTBOOK_KIND_NAMED] = 7,
    [FAULTBOOK_ANSWER_CHOSEN] = 6,
    [FAULTBOOK_PROVEN] = 5,
    [FAULTBOOK_EXCUSED] = 5,
    [FAULTBOOK_ASKED_TO_CLOSE] = 4,
    [FAULTBOOK_OPENED_AGAIN] = 5,
    [FAULTBOOK_ITEM_WAITS] = 4,
    [FAULTBOOK_ITEM_GOES_TO_LANDING] = 3,
    [FAULTBOOK_WORK_ENDED] = 4,
    [FAULTBOOK_WORK_WENT_BACK] = 5,
    [FAULTBOOK_IS_A_DOUBLE] = 1,
    [FAULTBOOK_WAS_NONE] = 1,
    [FAULTBOOK_SWEEP_ASKED] = 4,
    [FAULTBOOK_SWEEP_FINISHED] = 2,
    [FAULTBOOK_SWEEP_NOT_TAKEN] = 2,
};

static uint32_t take(uint64_t *bits, uint32_t range) {
    uint32_t value = *bits % range;
    *bits /= range;
    return value;
}

static faultbook_what any_fact(uint64_t *bits) {
    uint32_t left = take(bits, WEIGHTS);
    faultbook_what what = FAULTBOOK_OPENED;
    while (left >= weights[what]) {
        left -= weights[what];
        what++;
    }
    return what;
}

static faultbook_what next_fact(const faultbook_model *model, const faultbook_model_fault *fault) {
    faultbook_landing landing = faultbook_model_landing(model, fault->item);
    if (faultbook_model_judge(model, fault) == FAULTBOOK_YES) return FAULTBOOK_ASKED_TO_CLOSE;
    if (fault->kind == 0) return FAULTBOOK_KIND_NAMED;
    if (!faultbook_model_is_answered(fault)) return FAULTBOOK_ANSWER_CHOSEN;
    if (faultbook_model_control(fault) != FAULTBOOK_CONTROL_PROVEN) return FAULTBOOK_PROVEN;
    if (landing == FAULTBOOK_NOT_ON_ITS_WAY) return FAULTBOOK_ITEM_GOES_TO_LANDING;
    return landing == FAULTBOOK_ON_ITS_WAY ? FAULTBOOK_ITEM_WAITS : FAULTBOOK_WORK_ENDED;
}

static uint32_t recent(const faultbook_model *model, uint64_t *bits) {
    uint32_t back = take(bits, RECENT);
    return back < model->count ? model->count - 1u - back : 0;
}

static uint32_t place(const faultbook_model *model, uint64_t *bits, uint32_t index, uint32_t other) {
    uint32_t which = take(bits, PLACES);
    if (which == 0) return model->faults[other].item;
    if (which == 1) return take(bits, RARELY) == 0 ? 0 : 2u * other + 2u;
    return which < OWN_PLACES + 1u ? model->faults[index].item : 2u * index + 2u;
}

static void fill_opening(const faultbook_model *model, faultbook_fact *fact, uint64_t *bits) {
    if (take(bits, RARELY) != 0) fact->fault = model->step + 1u;
    if (take(bits, RARELY) != 0) fact->item = faultbook_model_item(2u * model->count + 3u);
    fact->earlier = take(bits, 2) == 0 ? 0 : fact->other;
    fact->seen = take(bits, SEEN) % (FAULTBOOK_SEEN_BY_TEST_RUN + 2u);
}

static void fill_answer(const faultbook_model *model, const faultbook_model_fault *about, faultbook_fact *fact, uint64_t *bits) {
    fact->answer = take(bits, ANSWERS) % (FAULTBOOK_REHEARSAL + 2u);
    fact->check = take(bits, CHECKS);
    fact->answered = model->step + 1u;
    if (fact->what != FAULTBOOK_PROVEN || take(bits, RARELY) == 0) return;
    fact->answered = about->answer.answered;
    if (about->check != 0 && take(bits, RARELY) != 0) fact->check = about->check;
}

static void fill_moments(const faultbook_model *model, faultbook_fact *fact, uint64_t *bits) {
    uint32_t ends = take(bits, ENDS);
    fact->now_us = model->now_us + (take(bits, MOMENTS) == 0 ? QUARTER_US : 0);
    fact->until_us = ends == 0 ? 0 : fact->now_us + (ends - 1u) * QUARTER_US;
    fact->yes = take(bits, RARELY);
}

faultbook_fact faultbook_model_draw(const faultbook_model *model, uint64_t bits) {
    faultbook_fact fact = {.what = any_fact(&bits)};
    uint32_t index = recent(model, &bits);
    uint32_t other = recent(model, &bits);
    bool guided = take(&bits, CHECKS) != 0 && model->count != 0 && faultbook_model_is_held(&model->faults[index]);
    if (guided) fact.what = next_fact(model, &model->faults[index]);
    fact.fault = model->faults[index].opening.fault;
    fact.other = model->faults[other].opening.fault;
    fact.item = faultbook_model_item(place(model, &bits, index, other));
    fact.kind = take(&bits, 2u * RARELY) == 0 && fact.what == FAULTBOOK_KIND_NAMED ? 0 : take(&bits, FAULTBOOK_MODEL_KINDS) + 1u;
    fact.project = take(&bits, FAULTBOOK_MODEL_PROJECTS) + 1u;
    fact.writer = take(&bits, WRITERS);
    fact.tree[0] = take(&bits, 2) == 0 ? 0 : 1;
    fact.work = take(&bits, CHECKS);
    fact.done = take(&bits, CHECKS) != 0;
    fill_moments(model, &fact, &bits);
    if (fact.what == FAULTBOOK_OPENED) fill_opening(model, &fact, &bits);
    else fill_answer(model, &model->faults[index], &fact, &bits);
    return fact;
}
