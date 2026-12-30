#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/pickrule/pickrule.h"
#include "lib/ds/pickrule/src/pickrule_internal.h"

static bool is_pace(pickrule_reason reason) {
    return reason >= PICKRULE_STOPPED && reason <= PICKRULE_NOT_MEASURED;
}

static bool ends_at_reset(pickrule_reason reason) {
    return reason == PICKRULE_LIMITED || reason == PICKRULE_TOO_FAST || reason == PICKRULE_NO_ROOM;
}

typedef struct walk {
    const pickrule_case *asked;
    pickrule_answer *answer;
    uint32_t row;
} walk;

static void refuse(const walk *here, uint64_t account, pickrule_reason reason) {
    pickrule_answer *answer = here->answer;
    if (answer->refused_count == PICKRULE_REFUSED_MOST) {
        answer->refused_more++;
        return;
    }
    answer->refused[answer->refused_count] = (pickrule_refusal){account, here->row, reason};
    answer->refused_count++;
}

static void wait_for(const walk *here, const pickrule_account *account) {
    pickrule_answer *answer = here->answer;
    if (!account->reset_known || account->reset_us <= here->asked->now_us) return;
    if (answer->again_known && answer->again_us <= account->reset_us) return;
    answer->again_us = account->reset_us;
    answer->again_known = true;
}

static void take(const walk *here, uint64_t account, pickrule_reason took) {
    const pickrule_rung *rung = &here->asked->rows->rungs[here->row];
    here->answer->account = account;
    here->answer->model = rung->model;
    here->answer->program = rung->program;
    here->answer->rung_row = here->row;
    here->answer->reason = took;
    here->answer->again_us = 0;
    here->answer->again_known = false;
}

static pickrule_reason attempt(const walk *here, pickrule_candidate candidate, pickrule_reason took) {
    pickrule_reason reason = pickrule_verdict(here->asked, &here->asked->rows->rungs[here->row], candidate);
    if (reason == PICKRULE_NO_REASON) {
        take(here, candidate.account->number, took);
        return reason;
    }
    refuse(here, candidate.account->number, reason);
    if (is_pace(reason)) here->answer->reason = PICKRULE_WAITS;
    if (ends_at_reset(reason)) wait_for(here, candidate.account);
    return reason;
}

static void try_neighbours(const walk *here, uint32_t vendor, uint64_t first) {
    pickrule_candidate next = pickrule_next(here->asked, vendor, (pickrule_candidate){NULL, PICKRULE_RIGHT_NONE});
    bool taken = false;
    while (!taken && next.account != NULL && next.right <= PICKRULE_RIGHT_LENT) {
        if (next.account->number != first) taken = attempt(here, next, PICKRULE_TOOK_NEIGHBOUR) == PICKRULE_NO_REASON;
        next = pickrule_next(here->asked, vendor, next);
    }
}

static const pickrule_binding *binding_of(const pickrule_case *asked, uint32_t vendor) {
    for (uint32_t index = 0; index < asked->rows->binding_count; index++) {
        const pickrule_binding *binding = &asked->rows->bindings[index];
        if (binding->goal == asked->question->goal && binding->vendor == vendor) return binding;
    }
    return NULL;
}

static void try_row(const walk *here) {
    uint32_t vendor = here->asked->rows->rungs[here->row].vendor;
    const pickrule_binding *binding = binding_of(here->asked, vendor);
    pickrule_candidate first = {NULL, PICKRULE_RIGHT_NONE};
    pickrule_reason reason;
    first = binding == NULL ? pickrule_next(here->asked, vendor, first) : pickrule_named(here->asked, vendor, binding->account);
    if (first.account == NULL) {
        refuse(here, binding == NULL ? 0 : binding->account, binding == NULL ? PICKRULE_NO_ACCOUNT : PICKRULE_BOUND_GONE);
        return;
    }
    reason = attempt(here, first, binding == NULL ? PICKRULE_TOOK_OLDEST : PICKRULE_TOOK_BOUND);
    if (is_pace(reason) && pickrule_vendor_of(here->asked->rows, vendor).change == PICKRULE_CHANGE_BY_ITSELF) {
        try_neighbours(here, vendor, first.account->number);
    }
}

static bool is_wished(const pickrule_question *question, const pickrule_rung *rung) {
    pickrule_work work = question->work == PICKRULE_PLAIN ? PICKRULE_PLAIN : PICKRULE_HARD;
    return rung->job == question->job && rung->work == work && rung->rung == question->rung;
}

void pickrule_choose(const pickrule_rows *rows, const pickrule_question *question, int64_t now_us, pickrule_answer *answer) {
    pickrule_case asked = {rows, question, now_us};
    *answer = (pickrule_answer){.reason = PICKRULE_NO_RUNG};
    if (question->person == 0 || question->goal == 0) {
        answer->reason = PICKRULE_NOBODY_ASKS;
        return;
    }
    for (uint32_t row = 0; row < rows->rung_count && answer->account == 0; row++) {
        if (!is_wished(question, &rows->rungs[row])) continue;
        if (answer->reason == PICKRULE_NO_RUNG) answer->reason = PICKRULE_NOTHING_FITS;
        try_row(&(walk){&asked, answer, row});
    }
}
