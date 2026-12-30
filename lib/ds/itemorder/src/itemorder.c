#include "lib/ds/itemorder/itemorder.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

static bool is_level(itemorder_level level) {
    return level >= ITEMORDER_NOW && level <= ITEMORDER_LATER;
}

static uint32_t level_of(const itemorder_row *row) {
    if (is_level(row->person_level)) return row->person_level;
    return is_level(row->agent_level) ? row->agent_level : ITEMORDER_USUAL;
}

static uint32_t place_of(const itemorder_row *row) {
    return row->place != 0 ? row->place - 1u : UINT32_MAX;
}

typedef enum risk_rank { RANK_LOW_RISK, RANK_UNKNOWN_RISK, RANK_HIGH_RISK } risk_rank;

static risk_rank risk_of(const itemorder_row *row) {
    if (row->risk == ITEMORDER_RISK_HIGH) return RANK_HIGH_RISK;
    return row->risk == ITEMORDER_RISK_LOW ? RANK_LOW_RISK : RANK_UNKNOWN_RISK;
}

itemorder_reason itemorder_ready(const itemorder_row *row) {
    if (row->number == 0) return ITEMORDER_NO_ITEM;
    if (row->waits_for_person) return ITEMORDER_WAITS_FOR_PERSON;
    if (row->waits_for_item) return ITEMORDER_WAITS_FOR_ITEM;
    if (row->folders_held) return ITEMORDER_FOLDERS_HELD;
    if (row->stage == ITEMORDER_OTHER_STEP) return ITEMORDER_READY;
    if (row->open_children != 0) return ITEMORDER_CHILDREN_OPEN;
    if (!row->design_read && !row->early) return ITEMORDER_DESIGN_UNREAD;
    return ITEMORDER_READY;
}

bool itemorder_before(const itemorder_row *left, const itemorder_row *right) {
    uint32_t left_level = level_of(left);
    uint32_t right_level = level_of(right);
    uint32_t left_place = place_of(left);
    uint32_t right_place = place_of(right);
    if (left_level != right_level) return left_level < right_level;
    if (left_place != right_place) return left_place < right_place;
    if (left->frees != right->frees) return left->frees > right->frees;
    if (left->age_ms != right->age_ms) return left->age_ms > right->age_ms;
    return left->number < right->number;
}

static bool is_part(const itemorder_row *row, uint64_t tree) {
    return row->tree == tree && row->number != 0 && row->number != tree;
}

static bool is_riskier(const itemorder_row *row, const itemorder_row *best) {
    if (best == NULL) return true;
    if (risk_of(row) != risk_of(best)) return risk_of(row) > risk_of(best);
    return itemorder_before(row, best);
}

const itemorder_row *itemorder_early(const itemorder_row *rows, uint32_t count, uint64_t tree) {
    const itemorder_row *best = NULL;
    for (uint32_t index = 0; index < count; index++) {
        const itemorder_row *row = &rows[index];
        if (!is_part(row, tree)) continue;
        if (row->early) return row;
        if (!row->last_level) continue;
        if (is_riskier(row, best)) best = row;
    }
    return best;
}

static bool is_taken(const bool *taken, uint32_t index) {
    return taken != NULL && taken[index];
}

const itemorder_row *itemorder_next(const itemorder_row *rows, uint32_t count, const bool *taken) {
    const itemorder_row *best = NULL;
    for (uint32_t index = 0; index < count; index++) {
        if (is_taken(taken, index)) continue;
        if (itemorder_ready(&rows[index]) != ITEMORDER_READY) continue;
        if (best == NULL || itemorder_before(&rows[index], best)) best = &rows[index];
    }
    return best;
}
