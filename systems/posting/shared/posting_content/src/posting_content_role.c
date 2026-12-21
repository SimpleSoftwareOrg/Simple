#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/shared/posting_content/src/posting_content_internal.h"

static void posting_content_role_bump(posting_content_state *state) {
    if (state->unapplied < UINT32_MAX) state->unapplied += 1u;
}

static uint32_t posting_content_find_role(const posting_content_state *state, uint32_t person) {
    for (uint32_t idx = 0; idx < POSTING_CONTENT_ROLES_CAP; idx++) {
        if (state->roles[idx].used != 0u && state->roles[idx].person == person) return idx;
    }
    return PC_NO_SLOT;
}

static uint32_t posting_content_free_role(const posting_content_state *state) {
    for (uint32_t idx = 0; idx < POSTING_CONTENT_ROLES_CAP; idx++) {
        if (state->roles[idx].used == 0u) return idx;
    }
    return PC_NO_SLOT;
}

static void posting_content_store_role(posting_content_state *state, uint32_t slot,
                                       uint32_t person, uint8_t role) {
    state->roles[slot] = (posting_content_role){.person = person, .role = role, .used = 1u};
}

void posting_content_book_on_role(void *raw, const ev_head *head, const editorial_posting_editor_set *event) {
    posting_content_state *state = raw;
    uint32_t slot;
    (void)head;
    if (state == NULL || event == NULL) return;
    if (event->person == 0u || event->role > POSTING_ROLE_EDITOR ||
        !pc_all_zero(event->reserved, sizeof event->reserved)) {
        posting_content_role_bump(state);
        return;
    }
    slot = posting_content_find_role(state, event->person);
    if (event->role == POSTING_ROLE_NONE) {
        if (slot != PC_NO_SLOT) state->roles[slot] = (posting_content_role){0};
        return;
    }
    if (slot == PC_NO_SLOT) slot = posting_content_free_role(state);
    if (slot == PC_NO_SLOT) { posting_content_role_bump(state); return; }
    posting_content_store_role(state, slot, event->person, event->role);
}

uint8_t posting_content_role_of(const posting_content_state *state, uint32_t person) {
    uint32_t slot;
    if (state == NULL || person == 0u) return POSTING_ROLE_NONE;
    slot = posting_content_find_role(state, person);
    if (slot == PC_NO_SLOT) return POSTING_ROLE_NONE;
    return state->roles[slot].role <= POSTING_ROLE_EDITOR ? state->roles[slot].role : POSTING_ROLE_NONE;
}
