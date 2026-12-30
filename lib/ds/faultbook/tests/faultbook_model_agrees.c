#include <stddef.h>
#include <string.h>

#include "lib/ds/faultbook/tests/faultbook_model.h"

enum { RECENT = 8 };

static faultbook g_model_again;

static bool same_item(faultbook_item item, uint32_t ident) {
    faultbook_item other = faultbook_model_item(ident);
    return item.seq == other.seq && item.cluster == other.cluster && item.epoch == other.epoch;
}

static bool same_origin(const faultbook_model_fault *fault, const faultbook_fault *row) {
    bool same = row->fault == fault->opening.fault && row->earlier == fault->earlier && row->other == fault->other;
    bool found = row->writer == fault->writer && row->tree[0] == fault->tree && row->seen == fault->opening.seen;
    return same && found && row->project == fault->opening.project && row->kind == fault->kind && same_item(row->item, fault->item);
}

static bool same_answer(const faultbook_model_fault *fault, const faultbook_fault *row) {
    const faultbook_fact *answer = &fault->answer;
    if (row->control != faultbook_model_control(fault)) return false;
    if (!faultbook_model_is_answered(fault)) return row->answered == 0 && row->answer == 0 && row->check == 0 && row->made_in.seq == 0;
    return row->answered == answer->answered && row->answer == answer->answer && row->check == fault->check &&
           same_item(row->made_in, faultbook_model_id(answer->item));
}

static bool same_way(const faultbook_model *model, const faultbook_model_fault *fault, const faultbook_fault *row) {
    uint32_t waited = model->waited_at[fault->item];
    faultbook_turn turn = waited > model->back_at[fault->item] ? FAULTBOOK_ITEM_WAITING : FAULTBOOK_ITEM_AT_WORK;
    if (model->ended_at[fault->item] > fault->opened_at) turn = FAULTBOOK_ITEM_ENDED;
    return row->turn == turn && row->landing == faultbook_model_landing(model, fault->item) &&
           same_item(row->guard_in, faultbook_model_guard(model, fault));
}

static bool same_end(const faultbook_model_fault *fault, const faultbook_fault *row) {
    bool ended = row->how == fault->how && row->closing == fault->closing && row->closed_us == fault->closed_us;
    return ended && row->yes == fault->yes && row->until_us == fault->until_us;
}

static bool same_faults(const faultbook_model *model, const faultbook *book) {
    uint32_t held = 0;
    for (uint32_t index = 0; index < model->count; index++) {
        const faultbook_model_fault *fault = &model->faults[index];
        const faultbook_fault *row = &book->faults[index];
        if (!same_origin(fault, row) || !same_answer(fault, row) || !same_way(model, fault, row) || !same_end(fault, row)) return false;
        if (faultbook_model_is_held(fault)) held++;
    }
    return book->count == model->count && book->held == held;
}

static bool same_verdicts(const faultbook_model *model, const faultbook *book) {
    uint32_t back = model->count < RECENT ? model->count : RECENT;
    for (uint32_t index = model->count - back; index < model->count; index++) {
        const faultbook_model_fault *fault = &model->faults[index];
        if (faultbook_may_close(book, fault->opening.fault, model->now_us) != faultbook_model_judge(model, fault)) return false;
    }
    return true;
}

static bool holds_no_more(const faultbook_model *model, const faultbook_model_fault *fault) {
    if (fault->how == FAULTBOOK_BY_EXCEPTION) return fault->until_us <= model->now_us;
    return fault->how == FAULTBOOK_CONTROL_TAKEN_OUT;
}

static bool same_next(const faultbook_model *model, const faultbook *book) {
    const faultbook_fault *opens = NULL;
    const faultbook_fault *closes = NULL;
    for (uint32_t index = model->count; index != 0; index--) {
        const faultbook_model_fault *fault = &model->faults[index - 1u];
        if (holds_no_more(model, fault)) opens = &book->faults[index - 1u];
        if (faultbook_model_judge(model, fault) == FAULTBOOK_YES) closes = &book->faults[index - 1u];
    }
    return faultbook_next_to_open(book, model->now_us) == opens && faultbook_next_to_close(book, model->now_us) == closes;
}

static bool same_kinds(const faultbook_model *model, const faultbook *book) {
    for (uint64_t kind = 1; kind <= FAULTBOOK_MODEL_KINDS; kind++) {
        const faultbook_kind *known = faultbook_find_kind(book, kind);
        uint64_t faults = 0;
        for (uint32_t index = 0; index < model->count; index++) faults += faultbook_model_counts(&model->faults[index], kind) ? 1u : 0u;
        if ((known == NULL ? 0 : known->faults) != faults) return false;
    }
    return true;
}

static bool same_sweep(const faultbook_model_sweep *sweep, const faultbook_sweep *row) {
    if (row == NULL) return sweep->state == FAULTBOOK_NO_SWEEP;
    return row->state == sweep->state && row->second == sweep->second && row->asked_us == sweep->asked_us && row->round == sweep->round;
}

static bool is_due(const faultbook_model *model, uint64_t kind, uint32_t project, faultbook_model_pair *pair) {
    const faultbook_model_sweep *sweep = &model->sweeps[kind][project];
    bool again = sweep->state == FAULTBOOK_SWEEP_LOST && model->now_us >= sweep->asked_us + FAULTBOOK_DAY_US;
    return (again || sweep->state == FAULTBOOK_SWEEP_WANTED) && faultbook_model_pairs(model, kind, project, pair);
}

static bool same_ask(const faultbook_model *model, const faultbook *book, uint32_t due) {
    faultbook_ask ask;
    faultbook_model_pair pair;
    if (!faultbook_next_to_sweep(book, model->now_us, &ask)) return due == 0;
    if (!is_due(model, ask.kind, ask.project, &pair) || ask.round != model->sweeps[ask.kind][ask.project].round + 1u) return false;
    return ask.pair[0].fault == pair.first->opening.fault && ask.pair[0].writer == pair.first->writer &&
           ask.pair[1].fault == pair.second->opening.fault && ask.pair[1].writer == pair.second->writer;
}

static bool same_sweeps(const faultbook_model *model, const faultbook *book) {
    faultbook_model_pair pair;
    uint32_t due = 0;
    for (uint64_t kind = 1; kind <= FAULTBOOK_MODEL_KINDS; kind++) {
        for (uint32_t project = 1; project <= FAULTBOOK_MODEL_PROJECTS; project++) {
            if (!same_sweep(&model->sweeps[kind][project], faultbook_find_sweep(book, kind, project))) return false;
            if (is_due(model, kind, project, &pair)) due++;
        }
    }
    return same_ask(model, book, due);
}

bool faultbook_model_agrees(const faultbook_model *model, const faultbook *book) {
    bool same = book->closings == model->closings && same_faults(model, book) && same_verdicts(model, book);
    return same && same_next(model, book) && same_kinds(model, book) && same_sweeps(model, book);
}

bool faultbook_model_step(faultbook_model *model, faultbook *book, const faultbook_fact *fact) {
    faultbook_rc rc = faultbook_apply(book, fact);
    return rc == faultbook_model_apply(model, fact) && faultbook_model_agrees(model, book);
}

bool faultbook_model_replays(const faultbook_model *model, const faultbook *book) {
    memset(&g_model_again, 0, sizeof g_model_again);
    for (uint32_t index = 0; index < model->step; index++) {
        faultbook_rc rc = faultbook_apply(&g_model_again, &model->facts[index]);
        if (rc != FAULTBOOK_YES && rc != FAULTBOOK_ASKS_FOR_A_SWEEP) return false;
    }
    return memcmp(&g_model_again, book, sizeof g_model_again) == 0;
}
