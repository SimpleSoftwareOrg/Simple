#include "lib/ds/faultbook/tests/faultbook_model.h"

#include <stddef.h>

typedef faultbook_rc (*model_rule)(faultbook_model *model, const faultbook_fact *fact);

uint32_t faultbook_model_id(faultbook_item item) {
    uint32_t ident = 0;
    while (ident < FAULTBOOK_MODEL_ITEMS && ident / 2u + 1u != item.seq) ident += 2u;
    return item.seq == 0 ? 0 : ident + item.epoch - 1u;
}

faultbook_item faultbook_model_item(uint32_t ident) {
    if (ident == 0) return (faultbook_item){0};
    return (faultbook_item){.seq = ident / 2u + 1u, .cluster = 1, .epoch = ident % 2u + 1u};
}

static faultbook_model_fault *fault_of(faultbook_model *model, uint64_t number) {
    for (uint32_t index = 0; index < model->count; index++) {
        if (model->faults[index].opening.fault == number) return &model->faults[index];
    }
    return NULL;
}

static faultbook_model_fault *fault_with(faultbook_model *model, uint32_t ident) {
    for (uint32_t index = 0; index < model->count; index++) {
        if (model->faults[index].item == ident) return &model->faults[index];
    }
    return NULL;
}

static faultbook_model_fault *goes_on_as(faultbook_model *model, uint64_t number) {
    faultbook_model_fault *fault = fault_of(model, number);
    while (fault != NULL && fault->how == FAULTBOOK_AS_DOUBLE) fault = fault_of(model, fault->other);
    return fault;
}

bool faultbook_model_is_held(const faultbook_model_fault *fault) {
    return fault->how == FAULTBOOK_STANDS_OPEN || fault->how == FAULTBOOK_BY_EXCEPTION || fault->how == FAULTBOOK_CONTROL_TAKEN_OUT;
}

bool faultbook_model_is_answered(const faultbook_model_fault *fault) {
    return fault->answered_at > fault->dropped_at;
}

faultbook_control faultbook_model_control(const faultbook_model_fault *fault) {
    if (fault->failed_at > fault->answered_at && fault->failed_at >= fault->dropped_at) return FAULTBOOK_CONTROL_NOT_ENOUGH;
    if (faultbook_model_is_answered(fault) && fault->proven_at > fault->answered_at) return FAULTBOOK_CONTROL_PROVEN;
    return FAULTBOOK_CONTROL_NOT_PROVEN;
}

faultbook_landing faultbook_model_landing(const faultbook_model *model, uint32_t ident) {
    if (model->went_at[ident] <= model->back_at[ident]) return FAULTBOOK_NOT_ON_ITS_WAY;
    return model->waited_at[ident] > model->went_at[ident] ? FAULTBOOK_LANDED : FAULTBOOK_ON_ITS_WAY;
}

uint32_t faultbook_model_guard(const faultbook_model *model, const faultbook_model_fault *fault) {
    return fault->guard_at > model->back_at[fault->guard_in] ? fault->guard_in : 0;
}

static uint32_t made_in(const faultbook_model_fault *fault) {
    return faultbook_model_is_answered(fault) ? faultbook_model_id(fault->answer.item) : 0;
}

static bool is_guarded(const faultbook_model *model, const faultbook_model_fault *fault) {
    uint32_t place = made_in(fault);
    if (faultbook_model_control(fault) != FAULTBOOK_CONTROL_PROVEN) return false;
    if (place == fault->item) return faultbook_model_landing(model, place) == FAULTBOOK_LANDED;
    return place == faultbook_model_guard(model, fault);
}

static bool is_awaited(const faultbook_model *model, const faultbook_model_fault *fault) {
    uint32_t ended = model->ended_at[fault->item];
    return ended > fault->opened_at || model->waited_at[fault->item] > model->back_at[fault->item];
}

static faultbook_rc lacks(const faultbook_model_fault *fault) {
    faultbook_control control = faultbook_model_control(fault);
    if (control == FAULTBOOK_CONTROL_PROVEN) return FAULTBOOK_NOT_LANDED;
    if (fault->yes != 0) return FAULTBOOK_ENDED;
    return control == FAULTBOOK_CONTROL_NOT_ENOUGH ? FAULTBOOK_NOT_ENOUGH : FAULTBOOK_NOT_PROVEN;
}

faultbook_rc faultbook_model_judge(const faultbook_model *model, const faultbook_model_fault *fault) {
    bool guarded = is_guarded(model, fault);
    bool excused = model->now_us < fault->until_us;
    if (!faultbook_model_is_held(fault)) return FAULTBOOK_ALREADY_CLOSED;
    if (fault->how == FAULTBOOK_BY_EXCEPTION && excused && !guarded) return FAULTBOOK_ALREADY_CLOSED;
    if (!guarded && !excused) return lacks(fault);
    return is_awaited(model, fault) ? FAULTBOOK_YES : FAULTBOOK_NOBODY_WAITS;
}

static void fail_control(faultbook_model *model, faultbook_model_fault *failed) {
    uint64_t check = failed->check;
    for (uint32_t index = 0; index < model->count; index++) {
        faultbook_model_fault *fault = &model->faults[index];
        bool same = check != 0 && faultbook_model_is_answered(fault) && fault->check == check && fault->kind == failed->kind;
        if (fault != failed && (!same || fault->how == FAULTBOOK_AS_DOUBLE || fault->how == FAULTBOOK_AS_NONE)) continue;
        fault->failed_at = model->step + 1u;
        if (faultbook_model_is_held(fault)) fault->dropped_at = model->step + 1u;
    }
}

static uint32_t held_in(const faultbook_model *model) {
    uint32_t held = 0;
    for (uint32_t index = 0; index < model->count; index++) held += faultbook_model_is_held(&model->faults[index]) ? 1u : 0u;
    return held;
}

static faultbook_rc open_fault(faultbook_model *model, const faultbook_fact *fact) {
    faultbook_model_fault *earlier = goes_on_as(model, fact->earlier);
    faultbook_model_fault *fault = &model->faults[model->count];
    if (fact->fault == fact->earlier || fact->item.seq == 0 || fact->seen > FAULTBOOK_SEEN_BY_TEST_RUN) return FAULTBOOK_INCOMPLETE;
    if (fault_of(model, fact->fault) != NULL || fault_with(model, faultbook_model_id(fact->item)) != NULL) return FAULTBOOK_FAULT_KNOWN;
    if (held_in(model) == FAULTBOOK_OPEN_MOST) return FAULTBOOK_FULL;
    if (earlier != NULL && earlier->how == FAULTBOOK_BY_CONTROL) fail_control(model, earlier);
    *fault = (faultbook_model_fault){.opening = *fact, .writer = fact->writer, .tree = fact->tree[0]};
    fault->earlier = earlier == NULL ? fact->earlier : earlier->opening.fault;
    fault->item = faultbook_model_id(fact->item);
    fault->opened_at = model->step + 1u;
    model->count++;
    return FAULTBOOK_YES;
}

static faultbook_rc lack_of(const faultbook_model_fault *fault) {
    if (fault == NULL) return FAULTBOOK_NO_SUCH_FAULT;
    return faultbook_model_is_held(fault) ? FAULTBOOK_YES : FAULTBOOK_ALREADY_CLOSED;
}

bool faultbook_model_counts(const faultbook_model_fault *fault, uint64_t kind) {
    return kind != 0 && fault->kind == kind && fault->how != FAULTBOOK_AS_DOUBLE && fault->how != FAULTBOOK_AS_NONE;
}

static const faultbook_model_fault *member_after(const faultbook_model *model, uint64_t kind, uint32_t joined_at) {
    const faultbook_model_fault *next = NULL;
    for (uint32_t index = 0; index < model->count; index++) {
        const faultbook_model_fault *fault = &model->faults[index];
        if (!faultbook_model_counts(fault, kind) || fault->joined_at <= joined_at) continue;
        if (next == NULL || fault->joined_at < next->joined_at) next = fault;
    }
    return next;
}

static bool want_sweep(faultbook_model *model, const faultbook_model_fault *fault, uint32_t project) {
    faultbook_model_sweep *sweep = &model->sweeps[fault->kind][project];
    bool here = project == fault->opening.project;
    bool wanted = sweep->state == FAULTBOOK_NO_SWEEP || (here && sweep->state == FAULTBOOK_SWEEP_OVER);
    if (wanted || (here && sweep->state == FAULTBOOK_SWEEP_LOST)) sweep->second = fault->opening.fault;
    if (wanted) sweep->state = FAULTBOOK_SWEEP_WANTED;
    return wanted;
}

static void take_origin(faultbook_model_fault *fault, const faultbook_fact *fact) {
    if (fact->writer != 0) fault->writer = fact->writer;
    if (fact->tree[0] != 0) fault->tree = fact->tree[0];
}

static faultbook_rc name_kind(faultbook_model *model, const faultbook_fact *fact) {
    faultbook_model_fault *fault = fault_of(model, fact->fault);
    const faultbook_model_fault *first = member_after(model, fact->kind, 0);
    faultbook_rc rc = lack_of(fault);
    bool asks;
    if (rc != FAULTBOOK_YES) return rc;
    if (fact->kind == 0) return FAULTBOOK_INCOMPLETE;
    take_origin(fault, fact);
    if (fault->kind == fact->kind) return FAULTBOOK_YES;
    fault->kind = fact->kind;
    fault->joined_at = model->step + 1u;
    if (first == NULL) return FAULTBOOK_YES;
    asks = want_sweep(model, fault, fault->opening.project);
    if (want_sweep(model, fault, first->opening.project)) asks = true;
    return asks ? FAULTBOOK_ASKS_FOR_A_SWEEP : FAULTBOOK_YES;
}

static faultbook_rc choose(faultbook_model *model, const faultbook_fact *fact) {
    faultbook_model_fault *fault = fault_of(model, fact->fault);
    faultbook_rc rc = lack_of(fault);
    if (rc != FAULTBOOK_YES) return rc;
    if (fault->kind == 0) return FAULTBOOK_NO_KIND;
    if (fact->answer < FAULTBOOK_BY_DESIGN || fact->answer > FAULTBOOK_REHEARSAL || fact->item.seq == 0) return FAULTBOOK_INCOMPLETE;
    fault->answer = *fact;
    fault->check = fact->check;
    fault->answered_at = model->step + 1u;
    return FAULTBOOK_YES;
}

static faultbook_rc prove(faultbook_model *model, const faultbook_fact *fact) {
    faultbook_model_fault *fault = fault_of(model, fact->fault);
    faultbook_rc rc = lack_of(fault);
    if (rc != FAULTBOOK_YES) return rc;
    if (!faultbook_model_is_answered(fault)) return FAULTBOOK_NOTHING_CHOSEN;
    if (fact->answered != fault->answer.answered) return FAULTBOOK_OTHER_ANSWER;
    if (fault->check != 0 && fact->check != fault->check) return FAULTBOOK_OTHER_CHECK;
    if (fact->check == 0 && fault->answer.answer > FAULTBOOK_BY_DESIGN && fault->answer.answer < FAULTBOOK_LIMIT) return FAULTBOOK_INCOMPLETE;
    fault->check = fact->check;
    fault->proven_at = model->step + 1u;
    return FAULTBOOK_YES;
}

static faultbook_rc excuse(faultbook_model *model, const faultbook_fact *fact) {
    faultbook_model_fault *fault = fault_of(model, fact->fault);
    faultbook_rc rc = lack_of(fault);
    if (rc != FAULTBOOK_YES) return rc;
    if (fact->yes == 0) return FAULTBOOK_NO_YES;
    if (fact->until_us == 0) return FAULTBOOK_NO_END;
    if (fact->until_us <= fact->now_us) return FAULTBOOK_ENDED;
    fault->yes = fact->yes;
    fault->until_us = fact->until_us;
    return FAULTBOOK_YES;
}

static void end(faultbook_model *model, faultbook_model_fault *fault, faultbook_how how) {
    model->closings++;
    fault->closing = model->closings;
    fault->closed_us = model->now_us;
    fault->how = how;
}

static faultbook_rc close_fault(faultbook_model *model, const faultbook_fact *fact) {
    faultbook_model_fault *fault = fault_of(model, fact->fault);
    faultbook_rc rc = fault == NULL ? FAULTBOOK_NO_SUCH_FAULT : faultbook_model_judge(model, fault);
    if (rc == FAULTBOOK_YES) end(model, fault, is_guarded(model, fault) ? FAULTBOOK_BY_CONTROL : FAULTBOOK_BY_EXCEPTION);
    return rc;
}

static faultbook_rc open_again(faultbook_model *model, const faultbook_fact *fact) {
    faultbook_model_fault *fault = fault_of(model, fact->fault);
    bool over;
    if (fault == NULL) return FAULTBOOK_NO_SUCH_FAULT;
    if (fault->how == FAULTBOOK_STANDS_OPEN) return FAULTBOOK_STILL_OPEN;
    over = fault->how == FAULTBOOK_BY_EXCEPTION && fault->until_us <= fact->now_us;
    if (!over && fault->how != FAULTBOOK_CONTROL_TAKEN_OUT) return FAULTBOOK_ALREADY_CLOSED;
    fault->how = FAULTBOOK_STANDS_OPEN;
    fault->closing = 0;
    fault->closed_us = 0;
    return FAULTBOOK_YES;
}

static faultbook_rc item_waits(faultbook_model *model, const faultbook_fact *fact) {
    uint32_t ident = faultbook_model_id(fact->item);
    faultbook_model_fault *fault = fault_with(model, ident);
    if (fault == NULL) return FAULTBOOK_UNKNOWN_WORK;
    model->waited_at[ident] = model->step + 1u;
    model->ended_at[ident] = 0;
    if (faultbook_model_landing(model, ident) == FAULTBOOK_LANDED || !faultbook_model_is_held(fault)) return FAULTBOOK_YES;
    if (made_in(fault) == ident) fault->dropped_at = model->step + 1u;
    return FAULTBOOK_YES;
}

static faultbook_rc item_goes(faultbook_model *model, const faultbook_fact *fact) {
    uint32_t ident = faultbook_model_id(fact->item);
    if (fault_with(model, ident) == NULL) return FAULTBOOK_UNKNOWN_WORK;
    if (faultbook_model_landing(model, ident) == FAULTBOOK_NOT_ON_ITS_WAY) model->went_at[ident] = model->step + 1u;
    return FAULTBOOK_YES;
}

static bool hears_its_own_end(const faultbook_model *model, faultbook_model_fault *fault) {
    bool landed = faultbook_model_landing(model, fault->item) == FAULTBOOK_LANDED;
    if (!landed && made_in(fault) == fault->item && faultbook_model_is_held(fault)) fault->dropped_at = model->step + 1u;
    return true;
}

static bool hears_the_end(faultbook_model *model, faultbook_model_fault *fault, const faultbook_fact *fact, bool landed) {
    uint32_t ident = faultbook_model_id(fact->item);
    uint32_t place = made_in(fault);
    bool wished = fault->opening.fault == fact->fault && (place == 0 || place == fault->item);
    if (fault->item == ident) return hears_its_own_end(model, fault);
    if (place != ident && !wished) return false;
    if (landed) {
        fault->guard_in = ident;
        fault->guard_at = model->step + 1u;
    }
    if (place == ident && !landed && faultbook_model_is_held(fault)) fault->dropped_at = model->step + 1u;
    return true;
}

static faultbook_rc work_ends(faultbook_model *model, const faultbook_fact *fact) {
    uint32_t ident = faultbook_model_id(fact->item);
    bool may_land = fault_with(model, ident) != NULL && faultbook_model_landing(model, ident) == FAULTBOOK_LANDED;
    bool lands = fact->work == FAULTBOOK_WORK_ALWAYS_LANDS || (fact->work == FAULTBOOK_WORK_MAY_LAND && may_land);
    uint32_t heard = 0;
    if (ident == 0) return FAULTBOOK_INCOMPLETE;
    for (uint32_t index = 0; index < model->count; index++) {
        if (hears_the_end(model, &model->faults[index], fact, fact->done && lands)) heard++;
    }
    if (heard == 0) return FAULTBOOK_UNKNOWN_WORK;
    model->ended_at[ident] = model->step + 1u;
    return FAULTBOOK_YES;
}

static bool hears_of_going_back(faultbook_model *model, faultbook_model_fault *fault, uint32_t ident) {
    bool concerns = fault->item == ident || made_in(fault) == ident;
    bool guarded = faultbook_model_guard(model, fault) == ident;
    if (!concerns) return guarded;
    fault->dropped_at = model->step + 1u;
    if (fault->how == FAULTBOOK_BY_CONTROL) fault->how = FAULTBOOK_CONTROL_TAKEN_OUT;
    return true;
}

static faultbook_rc work_goes_back(faultbook_model *model, const faultbook_fact *fact) {
    uint32_t ident = faultbook_model_id(fact->item);
    uint32_t heard = 0;
    if (ident == 0) return FAULTBOOK_INCOMPLETE;
    for (uint32_t index = 0; index < model->count; index++) heard += hears_of_going_back(model, &model->faults[index], ident) ? 1u : 0u;
    if (heard == 0) return FAULTBOOK_UNKNOWN_WORK;
    model->back_at[ident] = model->step + 1u;
    return FAULTBOOK_YES;
}

static faultbook_rc is_double(faultbook_model *model, const faultbook_fact *fact) {
    faultbook_model_fault *fault = fault_of(model, fact->fault);
    const faultbook_model_fault *other = goes_on_as(model, fact->other);
    faultbook_rc rc = lack_of(fault);
    if (rc != FAULTBOOK_YES) return rc;
    if (other == NULL || other == fault) return FAULTBOOK_NO_OTHER_FAULT;
    fault->other = other->opening.fault;
    end(model, fault, FAULTBOOK_AS_DOUBLE);
    return FAULTBOOK_YES;
}

static faultbook_rc was_none(faultbook_model *model, const faultbook_fact *fact) {
    faultbook_model_fault *fault = fault_of(model, fact->fault);
    faultbook_rc rc = lack_of(fault);
    if (rc != FAULTBOOK_YES) return rc;
    if (fact->yes == 0) return FAULTBOOK_NO_YES;
    fault->yes = fact->yes;
    end(model, fault, FAULTBOOK_AS_NONE);
    return FAULTBOOK_YES;
}

static bool suits(const faultbook_model_fault *first, const faultbook_model_fault *second, uint32_t project) {
    return first->opening.project == project || second->opening.project == project;
}

bool faultbook_model_pairs(const faultbook_model *model, uint64_t kind, uint32_t project, faultbook_model_pair *pair) {
    const faultbook_model_sweep *sweep = &model->sweeps[kind][project];
    const faultbook_model_fault *first = member_after(model, kind, 0);
    const faultbook_model_fault *last = NULL;
    const faultbook_model_fault *last_here = NULL;
    const faultbook_model_fault *next = first == NULL ? NULL : member_after(model, kind, first->joined_at);
    while (next != NULL) {
        if (last == NULL || last->opening.fault != sweep->second) last = next;
        if (next->opening.fault == sweep->second) last = next;
        if (next->opening.project == project) last_here = next;
        next = member_after(model, kind, next->joined_at);
    }
    if (last != NULL && !suits(first, last, project)) last = last_here;
    *pair = (faultbook_model_pair){first, last};
    return last != NULL;
}

static faultbook_rc ask_sweep(faultbook_model *model, const faultbook_fact *fact) {
    faultbook_model_sweep *sweep = &model->sweeps[fact->kind][fact->project];
    bool again = sweep->state == FAULTBOOK_SWEEP_LOST && fact->now_us >= sweep->asked_us + FAULTBOOK_DAY_US;
    faultbook_model_pair pair;
    if (sweep->state != FAULTBOOK_SWEEP_WANTED && !again) return FAULTBOOK_NO_SWEEP_WANTED;
    if (!faultbook_model_pairs(model, fact->kind, fact->project, &pair)) return FAULTBOOK_NO_SWEEP_WANTED;
    *sweep = (faultbook_model_sweep){FAULTBOOK_SWEEP_OUT, pair.second->opening.fault, fact->now_us, sweep->round + 1u};
    return FAULTBOOK_YES;
}

static faultbook_rc end_sweep(faultbook_model *model, const faultbook_fact *fact) {
    faultbook_model_sweep *sweep = &model->sweeps[fact->kind][fact->project];
    if (sweep->state != FAULTBOOK_SWEEP_OUT) return FAULTBOOK_NO_SWEEP_OUT;
    sweep->state = fact->what == FAULTBOOK_SWEEP_FINISHED ? FAULTBOOK_SWEEP_OVER : FAULTBOOK_SWEEP_LOST;
    return FAULTBOOK_YES;
}

faultbook_rc faultbook_model_apply(faultbook_model *model, const faultbook_fact *fact) {
    static const model_rule rules[] = {
        [FAULTBOOK_OPENED] = open_fault,        [FAULTBOOK_KIND_NAMED] = name_kind,
        [FAULTBOOK_ANSWER_CHOSEN] = choose,     [FAULTBOOK_PROVEN] = prove,
        [FAULTBOOK_EXCUSED] = excuse,           [FAULTBOOK_ASKED_TO_CLOSE] = close_fault,
        [FAULTBOOK_OPENED_AGAIN] = open_again,  [FAULTBOOK_ITEM_WAITS] = item_waits,
        [FAULTBOOK_ITEM_GOES_TO_LANDING] = item_goes, [FAULTBOOK_WORK_ENDED] = work_ends,
        [FAULTBOOK_WORK_WENT_BACK] = work_goes_back, [FAULTBOOK_IS_A_DOUBLE] = is_double,
        [FAULTBOOK_WAS_NONE] = was_none,        [FAULTBOOK_SWEEP_ASKED] = ask_sweep,
        [FAULTBOOK_SWEEP_FINISHED] = end_sweep, [FAULTBOOK_SWEEP_NOT_TAKEN] = end_sweep,
    };
    faultbook_rc rc;
    model->now_us = fact->now_us;
    rc = rules[fact->what](model, fact);
    if (rc != FAULTBOOK_YES && rc != FAULTBOOK_ASKS_FOR_A_SWEEP) return rc;
    model->facts[model->step] = *fact;
    model->step++;
    return rc;
}
