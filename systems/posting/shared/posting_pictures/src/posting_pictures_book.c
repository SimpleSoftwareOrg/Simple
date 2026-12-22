#include <string.h>

#include "systems/posting/shared/posting_pictures/posting_pictures.h"

uint32_t posting_pictures_find(const posting_pictures_book *book, const uint8_t event_id[POSTING_PICTURES_ID_BYTES]) {
    for (uint32_t slot = 0; slot < POSTING_PICTURES_ROWS; slot++) {
        const posting_pictures_row *row = &book->rows[slot];
        if (row->used != 0 && memcmp(row->event_id, event_id, POSTING_PICTURES_ID_BYTES) == 0) return slot;
    }
    return POSTING_PICTURES_ROWS;
}

posting_pictures_list posting_pictures_of(const posting_pictures_book *book, const uint8_t event_id[POSTING_PICTURES_ID_BYTES]) {
    uint32_t slot = posting_pictures_find(book, event_id);
    const posting_pictures_row *row;
    if (slot >= POSTING_PICTURES_ROWS) return (posting_pictures_list){.count = 0};
    row = &book->rows[slot];
    return (posting_pictures_list){.images = row->images, .count = row->count <= POSTING_PICTURES_PER_POST ? row->count : 0u};
}

void posting_pictures_hold(const posting_pictures_book *book, const uint8_t event_id[POSTING_PICTURES_ID_BYTES],
                           bool closed, posting_pictures_held *held) {
    uint32_t slot = posting_pictures_find(book, event_id);
    if (slot >= POSTING_PICTURES_ROWS || held->row[slot] == POSTING_PICTURES_OPEN) return;
    held->row[slot] = closed ? POSTING_PICTURES_CLOSED : POSTING_PICTURES_OPEN;
}

static uint32_t pictures_oldest(const posting_pictures_book *book, const posting_pictures_held *held, uint8_t use) {
    uint32_t best = POSTING_PICTURES_ROWS;
    for (uint32_t slot = 0; slot < POSTING_PICTURES_ROWS; slot++) {
        if (held->row[slot] != use) continue;
        if (best >= POSTING_PICTURES_ROWS || book->rows[slot].order < book->rows[best].order) best = slot;
    }
    return best;
}

static uint32_t pictures_free_slot(const posting_pictures_book *book, const posting_pictures_held *held) {
    uint32_t oldest;
    for (uint32_t slot = 0; slot < POSTING_PICTURES_ROWS; slot++) {
        if (book->rows[slot].used == 0) return slot;
    }
    oldest = pictures_oldest(book, held, POSTING_PICTURES_CLOSED);
    return oldest < POSTING_PICTURES_ROWS ? oldest : pictures_oldest(book, held, POSTING_PICTURES_UNKNOWN);
}

static uint32_t pictures_slot_for(const posting_pictures_book *book, const uint8_t event_id[POSTING_PICTURES_ID_BYTES],
                                  const posting_pictures_held *held) {
    uint32_t slot = posting_pictures_find(book, event_id);
    return slot < POSTING_PICTURES_ROWS ? slot : pictures_free_slot(book, held);
}

posting_pictures_why posting_pictures_would_set(const posting_pictures_book *book, const posting_pictures_change *change,
                                                const posting_pictures_held *held) {
    posting_pictures_why why = posting_pictures_post_list_check(change);
    if (why != POSTING_PICTURES_OK || change->count == 0) return why;
    return pictures_slot_for(book, change->event_id, held) < POSTING_PICTURES_ROWS ? POSTING_PICTURES_OK : POSTING_PICTURES_FULL;
}

static void pictures_forget(posting_pictures_book *book, const uint8_t event_id[POSTING_PICTURES_ID_BYTES]) {
    uint32_t slot = posting_pictures_find(book, event_id);
    if (slot < POSTING_PICTURES_ROWS) memset(&book->rows[slot], 0, sizeof book->rows[slot]);
}

posting_pictures_why posting_pictures_set(posting_pictures_book *book, const posting_pictures_change *change,
                                          const posting_pictures_held *held) {
    posting_pictures_why why = posting_pictures_would_set(book, change, held);
    posting_pictures_row *row;
    if (why != POSTING_PICTURES_OK) return why;
    if (change->count == 0) {
        pictures_forget(book, change->event_id);
        return POSTING_PICTURES_OK;
    }
    row = &book->rows[pictures_slot_for(book, change->event_id, held)];
    memset(row, 0, sizeof *row);
    memcpy(row->event_id, change->event_id, POSTING_PICTURES_ID_BYTES);
    if (book->next_order < UINT64_MAX) book->next_order += 1u;
    row->order = book->next_order;
    row->count = change->count;
    row->used = 1u;
    memcpy(row->images, change->images, change->bytes);
    return POSTING_PICTURES_OK;
}
