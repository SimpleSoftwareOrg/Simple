#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/publications/src/publications_glue.h"

static bool offer_untaken(const publications_record *record) {
    return record->state == EDITORIAL_PUB_DUE_STATE && record->mode == EDITORIAL_MODE_API && record->due_utc != 0 &&
           record->offer != PUBLICATIONS_OFFER_TAKEN;
}

static bool offer_wanted(const publications_record *record) {
    return offer_untaken(record) && record->offer == PUBLICATIONS_OFFER_AGAIN;
}

void publications_offer_taken(publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t channel) {
    uint32_t slot = publications_find_slot(book, pub_id);
    if (slot == PUBLICATIONS_NO_SLOT || book->records[slot].channel != channel) return;
    book->records[slot].offer = PUBLICATIONS_OFFER_TAKEN;
}

void publications_offer_ended(publications_book *book, const channels_ended *event, bool kept) {
    uint32_t slot = publications_find_slot(book, event->pub_id);
    if (slot == PUBLICATIONS_NO_SLOT || book->records[slot].state != EDITORIAL_PUB_DUE_STATE) return;
    if (event->call != 0u || event->result != CHANNELS_RESULT_CONTENT_REFUSED) return;
    book->records[slot].offer = kept ? PUBLICATIONS_OFFER_TAKEN : PUBLICATIONS_OFFER_AGAIN;
    if (!kept) book->offers = 1u;
}

bool publications_offer_room(publications_book *book, const channels_ended *event) {
    uint32_t count;
    if (event->result != CHANNELS_RESULT_QUEUE_BUSY || event->operation != CHANNELS_OP_SEND || event->call != 0u ||
        !publications_all_zero(event->pub_id, EDITORIAL_ID_BYTES)) return false;
    count = publications_safe_count(book);
    for (uint32_t slot = 0; slot < count; slot++) {
        publications_record *record = &book->records[slot];
        if (record->channel != event->channel || !offer_untaken(record)) continue;
        record->offer = PUBLICATIONS_OFFER_AGAIN;
        book->offers = 1u;
    }
    return true;
}

bool publications_offer_made(publications_book *book, uint32_t slot) {
    if (!offer_wanted(&book->records[slot])) return false;
    book->records[slot].offer = PUBLICATIONS_OFFER_NONE;
    return true;
}

void publications_offer_tick(publications_book *book) {
    uint32_t count = publications_safe_count(book);
    if (book->offers == 0u) return;
    for (uint32_t slot = 0; slot < count; slot++) {
        if (offer_wanted(&book->records[slot])) return;
    }
    book->offers = 0u;
}

static bool offer_emit(const publications_record *record, ev_out *out) {
    editorial_pub_due due;
    memset(&due, 0, sizeof due);
    memcpy(due.pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    memcpy(due.post_id, record->post_id, EDITORIAL_ID_BYTES);
    due.due_utc = record->due_utc;
    due.revision = record->revision;
    due.attempt = record->attempt;
    due.channel = record->channel;
    due.mode = record->mode;
    return publications_emit_pub_due(out, &due);
}

uint32_t publications_offer_again(const publications_book *book, ev_out *out) {
    uint32_t count = publications_safe_count(book);
    uint32_t found = 0;
    if (book->offers == 0u) return 0u;
    for (uint32_t slot = 0; slot < count && found <= PUBLICATIONS_OFFERS_MAX; slot++) {
        if (!offer_wanted(&book->records[slot])) continue;
        found++;
        if (found <= PUBLICATIONS_OFFERS_MAX) (void)offer_emit(&book->records[slot], out);
    }
    return found;
}
