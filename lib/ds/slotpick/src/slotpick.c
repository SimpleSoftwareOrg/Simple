#include "lib/ds/slotpick/slotpick.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

typedef enum rank { NOT_FOR_US = 0, OWN, MODES, OTHER } rank;

static bool same_digest(const slotpick_digest *left, const slotpick_digest *right) {
    static const slotpick_digest unknown = {{0}};
    return memcmp(left, right, sizeof *left) == 0 && memcmp(left, &unknown, sizeof *left) != 0;
}

static bool is_usable(const slotpick_slot *slot, const slotpick_question *question) {
    if (slot->project == 0 || slot->trust_group == 0) return false;
    return slot->trust_group == question->trust_group && same_digest(&slot->engine, &question->engine);
}

static uint64_t unused_s(const slotpick_slot *slot, uint64_t now_s) {
    return now_s > slot->used_s ? now_s - slot->used_s : 0;
}

static bool has_partner(const slotpick_table *table, const slotpick_question *question, uint32_t index) {
    for (uint32_t place = 0; place < table->count; place++) {
        const slotpick_slot *slot = &table->slots[place];
        if (place != index && slot->project == table->slots[index].project && is_usable(slot, question)) return true;
    }
    return false;
}

static bool may_go(const slotpick_table *table, const slotpick_question *question, uint32_t index) {
    uint64_t unused = unused_s(&table->slots[index], question->now_s);
    if (unused >= SLOTPICK_KEEP_S) return true;
    return unused >= SLOTPICK_FREE_S && has_partner(table, question, index);
}

static rank rank_of(const slotpick_table *table, const slotpick_question *question, uint32_t index) {
    const slotpick_slot *slot = &table->slots[index];
    if (slot->busy || !is_usable(slot, question)) return NOT_FOR_US;
    if (slot->project == question->project) return slot->modes == question->modes ? OWN : MODES;
    return may_go(table, question, index) ? OTHER : NOT_FOR_US;
}

static uint32_t differ_of(const slotpick_table *table, const slotpick_question *question, uint32_t index) {
    return same_digest(&table->slots[index].tree, &question->tree) ? 0 : question->differ[index];
}

static bool is_better(const slotpick_table *table, const slotpick_question *question, uint32_t index, uint32_t best) {
    uint32_t left = differ_of(table, question, index);
    uint32_t right = differ_of(table, question, best);
    if (left != right) return left < right;
    return table->slots[index].used_s < table->slots[best].used_s;
}

static uint32_t best_of(const slotpick_table *table, const slotpick_question *question, rank wanted) {
    uint32_t best = SLOTPICK_NO_SLOT;
    for (uint32_t index = 0; index < table->count; index++) {
        if (rank_of(table, question, index) != wanted) continue;
        if (best == SLOTPICK_NO_SLOT || is_better(table, question, index, best)) best = index;
    }
    return best;
}

static bool has_empty_place(const slotpick_table *table) {
    for (uint32_t index = 0; index < table->count; index++) {
        if (table->slots[index].project == 0 && !table->slots[index].busy) return true;
    }
    return table->count < SLOTPICK_SLOTS;
}

static slotpick_reason why_wait(const slotpick_table *table, const slotpick_question *question) {
    slotpick_reason reason = SLOTPICK_NONE_FITS;
    for (uint32_t index = 0; index < table->count; index++) {
        const slotpick_slot *slot = &table->slots[index];
        bool usable = is_usable(slot, question);
        if (usable && !slot->busy) return SLOTPICK_KEPT_FOR_OTHERS;
        if (slot->busy && (usable || slot->project == 0)) reason = SLOTPICK_ALL_BUSY;
    }
    return reason;
}

static slotpick_answer take(uint32_t index, slotpick_reason reason) {
    return (slotpick_answer){SLOTPICK_TAKE, reason, index};
}

static slotpick_answer no_slot(slotpick_kind kind, slotpick_reason reason) {
    return (slotpick_answer){kind, reason, SLOTPICK_NO_SLOT};
}

slotpick_answer slotpick_choose(const slotpick_table *table, const slotpick_question *question) {
    uint32_t index = SLOTPICK_NO_SLOT;
    if (question->use != SLOTPICK_LOOK) return no_slot(SLOTPICK_NEW, SLOTPICK_FOR_LANDING);
    if (table->count > SLOTPICK_SLOTS) return no_slot(SLOTPICK_WAIT, SLOTPICK_TOO_MANY);
    index = best_of(table, question, OWN);
    if (index != SLOTPICK_NO_SLOT) return take(index, SLOTPICK_OWN_PROJECT);
    if (question->room && has_empty_place(table)) return no_slot(SLOTPICK_NEW, SLOTPICK_NO_WARM_ONE);
    index = best_of(table, question, MODES);
    if (index != SLOTPICK_NO_SLOT) return take(index, SLOTPICK_OTHER_MODES);
    index = best_of(table, question, OTHER);
    if (index != SLOTPICK_NO_SLOT) return take(index, SLOTPICK_OTHER_PROJECT);
    return no_slot(SLOTPICK_WAIT, why_wait(table, question));
}
