#include <string.h>

#include "apps/club/app/tests/club_hand_matrix.h"

typedef struct left_counts {
    uint32_t tries;
    uint32_t arrived;
    uint32_t edits;
    uint32_t deletes;
} left_counts;

static left_counts left_at_held;
static left_counts left_at_back;
static bool left_is_handed;

static bool left_has_arrived(club_life_side side) {
    return side == CLUB_LIFE_SIDE_WELL || side == CLUB_LIFE_SIDE_LOST || side == CLUB_LIFE_SIDE_503_SENT ||
           side == CLUB_LIFE_SIDE_CUT || side == CLUB_LIFE_SIDE_TOO_LARGE;
}

static left_counts left_count(void) {
    left_counts counts = {.edits = club_life_telegram.edits, .deletes = club_life_telegram.deletes};
    for (uint32_t index = 0u; index < club_life_telegram.sends && index < CLUB_LIFE_ASKED; index++) {
        const club_life_asked *asked = &club_life_telegram.asked[index];
        if (strstr(asked->body, "Cobalt Night") == NULL) continue;
        counts.tries += 1u;
        counts.arrived += left_has_arrived(asked->answer) ? 1u : 0u;
    }
    return counts;
}

static bool left_way_holds(hand_matrix_way way) {
    return way != HAND_WAY_PAUSE_429;
}

static bool left_is_hand(hand_matrix_way way) {
    return way == HAND_WAY_MANUAL || way == HAND_WAY_DESK;
}

static bool left_waits_already(hand_matrix_wait wait_kind) {
    return wait_kind == HAND_WAIT_DUE_429 || wait_kind == HAND_WAIT_DUE_OFF ||
           wait_kind == HAND_WAIT_EDIT_429 || wait_kind == HAND_WAIT_EDIT_OFF;
}

void hand_matrix_left_mark_held(void) {
    left_at_held = left_count();
}

uint32_t hand_matrix_left_judge_held(const hand_matrix_cell *cell) {
    const left_counts now = left_count();
    const bool second_holds = cell->pair_mode == 1u && left_way_holds(cell->second_way);
    if (!left_way_holds(cell->first_way) && !second_holds) return 0u;
    if (now.tries == left_at_held.tries && now.edits == left_at_held.edits && now.deletes == left_at_held.deletes) return 0u;
    return HAND_FAULT_LEFT_WHILE_HELD;
}

void hand_matrix_left_mark_back(const hand_matrix_cell *cell, const hand_matrix_world *world) {
    const bool second = cell->pair_mode != 0u && left_is_hand(cell->second_way);
    const bool is_hand = left_is_hand(cell->first_way) || second;
    left_at_back = left_count();
    left_is_handed = is_hand && (left_waits_already(cell->wait_kind) || club_life_wall() >= world->due_utc);
}

uint32_t hand_matrix_left_judge(const hand_matrix_world *world) {
    const left_counts now = left_count();
    uint32_t faults = now.arrived > 1u ? HAND_FAULT_SENT_TWICE : 0u;
    if (world->is_withdrawn != 0u && now.tries != left_at_held.tries) faults |= HAND_FAULT_LEFT_AFTER_WITHDRAW;
    if (!left_is_handed || world->is_withdrawn != 0u || world->is_delete != 0u) return faults;
    if (now.tries != left_at_back.tries || now.edits != left_at_back.edits) faults |= HAND_FAULT_LEFT_AFTER_HAND;
    return faults;
}
