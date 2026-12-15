#include <stdbool.h>
#include <stdint.h>

#include "systems/house/knowhow/knowhow_keep/src/knowhow_keep_glue.h"

static void unapplied(knowhow_receipts *state) {
    if (state->unapplied < UINT32_MAX) state->unapplied++;
}

static uint32_t receipt_count(const knowhow_receipts *state) {
    return state->count < KNOWHOW_KEEP_ARTICLES ? state->count : KNOWHOW_KEEP_ARTICLES;
}

static knowhow_receipt *receipt_for(knowhow_receipts *state, uint32_t article, bool *fresh) {
    uint32_t count = receipt_count(state);
    *fresh = false;
    for (uint32_t index = 0; index < count; index++) {
        if (state->receipts[index].article == article) return &state->receipts[index];
    }
    if (count >= KNOWHOW_KEEP_ARTICLES) return NULL;
    *fresh = true;
    return &state->receipts[count];
}

static uint32_t reader_place(knowhow_receipts *state, uint32_t person) {
    uint32_t place = knowhow_keep_reader(state, person);
    uint32_t count = state->reader_count < KNOWHOW_KEEP_READERS ? state->reader_count : KNOWHOW_KEEP_READERS;
    if (place < KNOWHOW_KEEP_READERS || count >= KNOWHOW_KEEP_READERS) return place;
    state->readers[count] = person;
    state->reader_count = count + 1u;
    return count;
}

static uint32_t place_for(knowhow_receipts *state, const knowhow_read *event, const knowhow_receipt *receipt, bool fresh) {
    uint32_t place = 0;
    if (!fresh && event->version < receipt->version) return KNOWHOW_KEEP_READERS;
    place = reader_place(state, event->person);
    if (place >= KNOWHOW_KEEP_READERS || fresh || event->version > receipt->version) return place;
    return (receipt->readers & ((uint64_t)1u << place)) == 0u ? place : KNOWHOW_KEEP_READERS;
}

void knowhow_keep_receipts_on_read(knowhow_receipts *state, const ev_head *head, const knowhow_read *event) {
    bool fresh = false;
    knowhow_receipt *receipt = NULL;
    uint32_t place = KNOWHOW_KEEP_READERS;
    (void)head;
    if (event->article != 0u && event->version != 0u && event->person != 0u) receipt = receipt_for(state, event->article, &fresh);
    if (receipt != NULL) place = place_for(state, event, receipt, fresh);
    if (place >= KNOWHOW_KEEP_READERS) {
        unapplied(state);
        return;
    }
    if (fresh || event->version > receipt->version) *receipt = (knowhow_receipt){.article = event->article, .version = event->version};
    if (fresh) state->count = receipt_count(state) + 1u;
    receipt->readers |= (uint64_t)1u << place;
}
