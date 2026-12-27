#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evplan/src/evplan_internal.h"

typedef struct evplan_pair {
    const evplan *from;
    const evplan *into;
    const evplan_instance *old;
    const evplan_instance *fresh;
    uint16_t system;
} evplan_pair;

static bool pair_at(evplan_pair *pair, uint16_t number) {
    pair->old = evplan_instance_at(pair->from, pair->system, number);
    pair->fresh = evplan_instance_at(pair->into, pair->system, number);
    return pair->old != NULL && pair->fresh != NULL;
}

static const ev_selector *selector_of(const evplan_instance *instance, uint16_t index) {
    return &instance->module->selectors[index];
}

static uint16_t partner_of(const evplan_pair *pair, const ev_selector *wanted) {
    for (uint16_t index = 0; index < pair->old->module->selector_count; index++) {
        if (evplan_same_name(selector_of(pair->old, index)->name, wanted->name)) return index;
    }
    return EVPLAN_NONE;
}

static uint32_t folds_into(const evplan *plan, const evplan_kind *row, uint32_t selector) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < row->fold_count; index++) {
        if (plan->tables.refs[row->folds + index].selector == selector) found++;
    }
    return found;
}

static bool same_kinds(const evplan_pair *pair, uint32_t left, uint32_t right) {
    const evplan_system *old = &pair->from->systems[pair->system];
    uint32_t rows = evplan_system_rows(old);
    if (rows != evplan_system_rows(&pair->into->systems[pair->system])) return false;
    for (uint32_t row = 0; row < rows; row++) {
        uint16_t kind = evplan_kind_at_row(old, row);
        const evplan_kind *from = evplan_kind_of(pair->from, pair->system, kind);
        const evplan_kind *next = evplan_kind_of(pair->into, pair->system, kind);
        if (from == NULL || next == NULL) return false;
        if (folds_into(pair->from, from, left) != folds_into(pair->into, next, right)) return false;
    }
    return true;
}

static bool all_zero(const unsigned char *bytes, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

static bool same_start(const evplan_pair *pair, const ev_selector *old, const ev_selector *fresh) {
    const unsigned char *left = pair->old->initial;
    const unsigned char *right = pair->fresh->initial;
    if (left == NULL && right == NULL) return true;
    if (left == NULL) return all_zero(right + fresh->offset, fresh->bytes);
    if (right == NULL) return all_zero(left + old->offset, old->bytes);
    return memcmp(left + old->offset, right + fresh->offset, fresh->bytes) == 0;
}

static bool selector_fits(const evplan_pair *pair, uint16_t index) {
    const ev_selector *fresh = selector_of(pair->fresh, index);
    const ev_selector *old;
    uint16_t partner;
    if (fresh->fold_count == 0) return true;
    partner = partner_of(pair, fresh);
    if (partner == EVPLAN_NONE) return false;
    old = selector_of(pair->old, partner);
    if (old->bytes != fresh->bytes || old->mark != fresh->mark || !same_start(pair, old, fresh)) return false;
    return same_kinds(pair, (uint32_t)pair->old->first_selector + partner, (uint32_t)pair->fresh->first_selector + index);
}

static bool stands_apart(const evplan_pair *pair) {
    uint16_t count = evplan_instance_count(pair->from, pair->system);
    for (uint16_t number = 0; number < count; number++) {
        const evplan_instance *old = evplan_instance_at(pair->from, pair->system, number);
        if (old == NULL || evplan_states_meet(old, pair->fresh)) return false;
    }
    return true;
}

static bool instance_fits(const evplan_pair *pair, evplan_misfit *misfit) {
    const ev_module *fresh = pair->fresh->module;
    if (pair->old->subsystem != pair->fresh->subsystem || !evplan_same_name(pair->old->module->name, fresh->name)) return false;
    if (!stands_apart(pair)) return false;
    for (uint16_t index = 0; index < fresh->selector_count; index++) {
        misfit->selector = index;
        if (!selector_fits(pair, index)) return false;
    }
    misfit->selector = EVPLAN_NONE;
    return true;
}

bool evplan_can_carry(const evplan *from, const evplan *into, uint16_t system, evplan_misfit *misfit) {
    evplan_pair pair = {.from = from, .into = into, .system = system};
    uint16_t count = evplan_instance_count(from, system);
    *misfit = (evplan_misfit){EVPLAN_NONE, EVPLAN_NONE};
    if (count == 0 || count != evplan_instance_count(into, system)) return false;
    for (uint16_t number = 0; number < count; number++) {
        misfit->instance = number;
        if (!pair_at(&pair, number) || !instance_fits(&pair, misfit)) return false;
    }
    misfit->instance = EVPLAN_NONE;
    return true;
}

static void carry_instance(const evplan_pair *pair) {
    unsigned char *state = pair->fresh->state;
    const unsigned char *kept = pair->old->state;
    for (uint16_t index = 0; index < pair->fresh->module->selector_count; index++) {
        const ev_selector *fresh = selector_of(pair->fresh, index);
        uint16_t partner = fresh->fold_count == 0 ? EVPLAN_NONE : partner_of(pair, fresh);
        if (partner == EVPLAN_NONE) continue;
        memcpy(state + fresh->offset, kept + selector_of(pair->old, partner)->offset, fresh->bytes);
    }
}

void evplan_carry(const evplan *from, const evplan *into, uint16_t system) {
    evplan_pair pair = {.from = from, .into = into, .system = system};
    evplan_clear_states(into, system);
    for (uint16_t number = 0; pair_at(&pair, number); number++) carry_instance(&pair);
}
