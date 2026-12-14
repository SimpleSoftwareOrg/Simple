#include "systems/outside/icash/icash_parse_lines/src/icash_parse_lines_part.h"

#include <string.h>

static uint32_t receipt_of(const outcall_go *event) {
    icash_arg arg;
    memcpy(&arg, event->arg, sizeof arg);
    return arg.item_id;
}

static bool claimed(const outcall_go *event) {
    return event->operation == ICASH_OP_RECEIPT || event->operation == ICASH_OP_LINES;
}

void icash_parse_lines_gos_on_go(icash_parse_lines_gos *state, const ev_head *head, const outcall_go *event) {
    icash_parse_lines_go *slot;
    if (event->service != ICASH_PARSE_LINES_SERVICE || !claimed(event) || head->seq == 0) return;
    slot = &state->gos[state->next % ICASH_PARSE_LINES_GOS];
    memset(slot, 0, sizeof *slot);
    slot->seq = head->seq;
    slot->receipt = receipt_of(event);
    slot->open = 1;
    state->next = (state->next + 1u) % ICASH_PARSE_LINES_GOS;
}

void icash_parse_lines_gos_on_put(icash_parse_lines_gos *state, const ev_head *head, const mix_put_receipt_lines *event) {
    (void)head;
    for (uint32_t index = 0; index < ICASH_PARSE_LINES_GOS; index++) {
        icash_parse_lines_go *slot = &state->gos[index];
        if (slot->open != 0 && slot->receipt == event->receipt) slot->open = 0;
    }
    if (state->emitted < UINT32_MAX) state->emitted++;
}

const icash_parse_lines_go *icash_parse_lines_go_of(const icash_parse_lines_gos *gos, uint64_t seq) {
    if (gos == NULL || seq == 0) return NULL;
    for (uint32_t index = 0; index < ICASH_PARSE_LINES_GOS; index++) {
        if (gos->gos[index].open != 0 && gos->gos[index].seq == seq) return &gos->gos[index];
    }
    return NULL;
}
