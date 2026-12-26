#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itembook/src/itembook_internal.h"

enum { CAUSE_SLOTS = ITEMBOOK_ROWS_MOST, DAY_MS = 86400000 };

static uint32_t bucket_of_number(uint64_t number) {
    unsigned char bytes[sizeof number];
    memcpy(bytes, &number, sizeof bytes);
    return slotindex_of_bytes(bytes, sizeof bytes);
}

static bool same_cause(const itembook_cause *first, const itembook_cause *second) {
    return first->number == second->number && first->project == second->project && first->kind == second->kind;
}

itembook_cause itembook_cause_of(const itembook_item *item) {
    return (itembook_cause){.number = item->cause, .project = item->project, .kind = item->cause_kind};
}

uint32_t itembook_slot_of_cause(const itembook *book, const itembook_cause *cause) {
    const slotindex *index = &book->state->index;
    uint32_t slot = slotindex_first(index, bucket_of_number(cause->number));
    for (; slot != ITEMBOOK_NONE; slot = slotindex_next(index, slot)) {
        itembook_cause own;
        if (slot < CAUSE_SLOTS) continue;
        own = itembook_cause_of(&book->rows[slot - CAUSE_SLOTS].item);
        if (same_cause(&own, cause)) return slot - CAUSE_SLOTS;
    }
    return ITEMBOOK_NONE;
}

static uint32_t slot_of_ended(const itembook_state *state, const itembook_cause *cause) {
    const slotindex *index = &state->ended_index;
    uint32_t slot = slotindex_first(index, bucket_of_number(cause->number));
    while (slot != ITEMBOOK_NONE && !same_cause(&state->ended[slot].cause, cause)) slot = slotindex_next(index, slot);
    return slot;
}

static void join_neighbours(itembook_state *state, uint32_t older, uint32_t newer) {
    *(older == 0 ? &state->oldest : &state->ended[older - 1u].newer) = newer;
    *(newer == 0 ? &state->newest : &state->ended[newer - 1u].older) = older;
}

static void forget_ended(itembook_state *state, uint32_t slot) {
    const itembook_ended *ended = &state->ended[slot];
    join_neighbours(state, ended->older, ended->newer);
    slotindex_drop(&state->ended_index, bucket_of_number(ended->cause.number), slot);
}

static void line_up(itembook_state *state, uint32_t slot) {
    itembook_ended *ended = &state->ended[slot];
    ended->older = state->newest;
    while (ended->older != 0 && state->ended[ended->older - 1u].closed_ms > ended->closed_ms) {
        ended->newer = ended->older;
        ended->older = state->ended[ended->older - 1u].older;
    }
    join_neighbours(state, ended->older, slot + 1u);
    join_neighbours(state, slot + 1u, ended->newer);
}

static uint32_t free_ended(itembook_state *state, const itembook_cause *cause, uint64_t closed_ms) {
    uint32_t slot = slot_of_ended(state, cause);
    if (slot == ITEMBOOK_NONE && state->ended_count < ITEMBOOK_ENDED_MOST) return state->ended_count++;
    if (slot == ITEMBOOK_NONE) slot = state->oldest - 1u;
    if (state->ended[slot].closed_ms > closed_ms) return ITEMBOOK_NONE;
    forget_ended(state, slot);
    return slot;
}

void itembook_list_cause(const itembook *book, uint32_t slot) {
    itembook_cause cause = itembook_cause_of(&book->rows[slot].item);
    if (cause.number != 0) slotindex_add(&book->state->index, bucket_of_number(cause.number), CAUSE_SLOTS + slot);
}

void itembook_end_cause(const itembook *book, uint32_t slot, const itembook_version *version) {
    const itembook_row *row = &book->rows[slot];
    itembook_state *state = book->state;
    itembook_cause cause = itembook_cause_of(&row->item);
    uint32_t place;
    if (cause.number == 0) return;
    slotindex_drop(&state->index, bucket_of_number(cause.number), CAUSE_SLOTS + slot);
    place = free_ended(state, &cause, row->closed_ms);
    if (place == ITEMBOOK_NONE) return;
    state->ended[place] = (itembook_ended){.cause = cause, .item = row->item.key, .closed_ms = row->closed_ms, .how = row->how};
    state->ended[place].version = version->number;
    state->ended[place].version_kind = version->kind;
    line_up(state, place);
    slotindex_add(&state->ended_index, bucket_of_number(cause.number), place);
}

itembook_known itembook_knows(const itembook *book, const itembook_cause *cause, uint64_t now_ms) {
    uint32_t slot = itembook_slot_of_cause(book, cause);
    const itembook_ended *ended;
    if (slot != ITEMBOOK_NONE) return (itembook_known){.item = book->rows[slot].item.key};
    slot = slot_of_ended(book->state, cause);
    if (slot == ITEMBOOK_NONE) return (itembook_known){0};
    ended = &book->state->ended[slot];
    if (now_ms > ended->closed_ms && now_ms - ended->closed_ms > ITEMBOOK_ENDED_DAYS * (uint64_t)DAY_MS) return (itembook_known){0};
    return (itembook_known){.item = ended->item, .version = {.number = ended->version, .kind = ended->version_kind}, .how = ended->how};
}

bool itembook_closed_for(const itembook *book, const itembook_cause *cause, const itembook_version *version, uint64_t now_ms) {
    itembook_version last = itembook_knows(book, cause, now_ms).version;
    return version->number != 0 && last.number == version->number && last.kind == version->kind;
}
