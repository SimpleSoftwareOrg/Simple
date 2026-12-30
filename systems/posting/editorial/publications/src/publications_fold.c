#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/publications/src/publications_glue.h"
#include "systems/posting/shared/posting_channel_mode/posting_channel_mode.h"

static void store_text(char *dest, uint16_t cap, ev_bytes tail, uint16_t *out_len) {
    uint32_t len = tail.len;
    uint16_t stored;
    if (len > cap) len = cap;
    memcpy(&stored, &len, sizeof stored);
    memset(dest, 0, cap);
    if (stored > 0 && tail.bytes != NULL) memcpy(dest, tail.bytes, stored);
    *out_len = stored;
}

static uint32_t find_matching_slot(const publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                   uint8_t channel) {
    uint32_t slot = publications_find_slot(book, pub_id);
    if (slot == PUBLICATIONS_NO_SLOT || book->records[slot].channel != channel) return PUBLICATIONS_NO_SLOT;
    return slot;
}

static uint32_t checked_slot_for(publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                 uint8_t channel, publications_reason field_result) {
    uint32_t slot;
    if (field_result != PUB_REASON_OK) {
        posting_pub_bump_counter(&book->n_ignored);
        return PUBLICATIONS_NO_SLOT;
    }
    slot = find_matching_slot(book, pub_id, channel);
    if (slot == PUBLICATIONS_NO_SLOT) posting_pub_bump_counter(&book->n_ignored);
    return slot;
}

static bool allow_fold_move(publications_book *book, uint32_t slot, uint8_t to_state, const publications_move *move) {
    publications_transition step = {.from_state = book->records[slot].state, .to_state = to_state,
                                    .actor = move->actor, .mode = book->records[slot].mode,
                                    .confirmed = move->reserved[0],
                                    .is_change = book->records[slot].due_utc == 0 ? 1u : 0u,
                                    .is_unsent = posting_pub_is_unsent(&book->records[slot]) ? 1u : 0u};
    if (publications_check_transition(&step) != PUB_REASON_OK) {
        posting_pub_bump_counter(&book->n_ignored);
        return false;
    }
    return true;
}

static void init_due_record(publications_record *record, const editorial_pub_due *event, int64_t time_us) {
    memset(record, 0, sizeof *record);
    memcpy(record->pub_id, event->pub_id, EDITORIAL_ID_BYTES);
    memcpy(record->post_id, event->post_id, EDITORIAL_ID_BYTES);
    record->due_utc = event->due_utc; record->created_us = time_us; record->changed_us = time_us;
    record->revision = event->revision; record->attempt = event->attempt;
    record->state = EDITORIAL_PUB_DUE_STATE; record->channel = event->channel;
    record->mode = event->mode; record->actor = EDITORIAL_PUB_ACTOR_SYSTEM;
}

static void requeue_due_record(publications_book *book, uint32_t slot, const editorial_pub_due *event, int64_t time_us) {
    publications_record *record = &book->records[slot];
    record->due_utc = event->due_utc; record->changed_us = time_us;
    record->attempt = event->attempt; record->mode = event->mode;
    record->state = EDITORIAL_PUB_DUE_STATE; record->outcome = 0; record->retryable = 0;
    record->http_status = 0; record->reason = 0; record->text_bytes = 0; record->offer = PUBLICATIONS_OFFER_NONE;
    record->is_number_answered = 0;
    memset(book->texts[slot], 0, EDITORIAL_ERROR_MAX);
}

static void add_due_record(publications_book *book, const editorial_pub_due *event, int64_t time_us) {
    const uint32_t next = book->count;
    if (next >= PUBLICATIONS_CAP || !publications_index_insert(book, event->pub_id, next)) {
        posting_pub_bump_counter(&book->n_ignored);
        return;
    }
    init_due_record(&book->records[next], event, time_us);
    book->count = next + 1u;
    if (event->mode == EDITORIAL_MODE_DESK) publications_queue_desk_check(book, event->pub_id, event->channel);
}

static void apply_due_slot(publications_book *book, uint32_t slot, const editorial_pub_due *event, int64_t time_us) {
    if (slot == PUBLICATIONS_NO_SLOT) {
        add_due_record(book, event, time_us);
        return;
    }
    if (book->records[slot].channel == event->channel && publications_offer_made(book, slot)) return;
    if (book->records[slot].channel != event->channel ||
        (book->records[slot].state != EDITORIAL_PUB_FAILED_STATE &&
         book->records[slot].state != EDITORIAL_PUB_WAITS_PERSON_STATE)) {
        posting_pub_bump_counter(&book->n_ignored); return;
    }
    requeue_due_record(book, slot, event, time_us);
    if (event->mode == EDITORIAL_MODE_DESK) publications_queue_desk_check(book, event->pub_id, event->channel);
}

void publications_book_on_pub_due(void *state, const ev_head *head, const editorial_pub_due *event) {
    publications_book *book = state;
    if (book == NULL || head == NULL) return;
    if (publications_check_due_fields(event) != PUB_REASON_OK ||
        !posting_pub_key_matches(event->pub_id, event->post_id, event->revision, event->channel)) {
        posting_pub_bump_counter(&book->n_ignored);
        return;
    }
    apply_due_slot(book, publications_find_slot(book, event->pub_id), event, head->time_us);
}

static void clear_pub_pending(publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t op_kind) {
    publications_clear_pending(book, pub_id, op_kind);
    publications_clear_pending(book, pub_id, PUBLICATIONS_OP_DESK_CHECK);
}

void publications_book_on_pub_in_flight(void *state, const ev_head *head, const editorial_pub_in_flight *event) {
    publications_book *book = state;
    publications_move move = {0};
    uint32_t slot;
    if (book == NULL || head == NULL || event == NULL) return;
    clear_pub_pending(book, event->pub_id, PUBLICATIONS_OP_FLIGHT);
    slot = checked_slot_for(book, event->pub_id, event->channel, publications_check_flight_fields(event));
    if (slot == PUBLICATIONS_NO_SLOT) return;
    move.actor = posting_pub_flight_actor_map(event->actor);
    if (!allow_fold_move(book, slot, EDITORIAL_PUB_IN_FLIGHT_STATE, &move)) return;
    book->records[slot].call_seq = event->call_seq; book->records[slot].deadline_utc = event->deadline_utc;
    book->records[slot].call = event->call; book->records[slot].attempt = event->attempt;
    book->records[slot].actor = move.actor; book->records[slot].state = EDITORIAL_PUB_IN_FLIGHT_STATE;
    book->records[slot].changed_us = head->time_us;
}

static void apply_live_data(publications_book *book, uint32_t slot, const editorial_pub_live *event, ev_bytes tail) {
    ev_bytes remote = {.bytes = tail.bytes, .len = event->remote_id_bytes};
    ev_bytes url = {.bytes = tail.bytes != NULL ? tail.bytes + event->remote_id_bytes : NULL, .len = event->url_bytes};
    bool was_live = book->records[slot].state == EDITORIAL_PUB_LIVE_STATE;
    publications_note_number(book, slot, event->actor, (core_str_t){(const char *)remote.bytes, remote.len});
    if (!was_live || event->remote_id_bytes != 0) store_text(book->remote_ids[slot], EDITORIAL_REMOTE_ID_MAX, remote, &book->records[slot].remote_id_bytes);
    if (!was_live || event->url_bytes != 0) store_text(book->urls[slot], EDITORIAL_URL_MAX, url, &book->records[slot].url_bytes);
    book->records[slot].live_utc = event->live_utc; book->records[slot].person = event->person;
    book->records[slot].actor = event->actor; book->records[slot].confirmed = event->confirmed;
    book->records[slot].state = EDITORIAL_PUB_LIVE_STATE;
}

void publications_book_on_pub_live(void *state, const ev_head *head, const editorial_pub_live *event, ev_bytes tail) {
    publications_book *book = state;
    publications_move move = {0};
    uint32_t slot;
    if (book == NULL || head == NULL || event == NULL) return;
    clear_pub_pending(book, event->pub_id, PUBLICATIONS_OP_LIVE);
    slot = checked_slot_for(book, event->pub_id, event->channel, publications_check_live_fields(event, tail.len));
    if (slot == PUBLICATIONS_NO_SLOT) return;
    move.actor = event->actor;
    move.reserved[0] = event->confirmed;
    if (!allow_fold_move(book, slot, EDITORIAL_PUB_LIVE_STATE, &move)) return;
    apply_live_data(book, slot, event, tail);
    book->records[slot].changed_us = head->time_us;
}

void publications_book_on_pub_failed(void *state, const ev_head *head, const editorial_pub_failed *event, ev_bytes tail) {
    publications_book *book = state;
    publications_move move = {0};
    uint32_t slot;
    if (book == NULL || head == NULL || event == NULL) return;
    clear_pub_pending(book, event->pub_id, PUBLICATIONS_OP_FAILED);
    slot = checked_slot_for(book, event->pub_id, event->channel, publications_check_failed_fields(event, tail.len));
    if (slot == PUBLICATIONS_NO_SLOT) return;
    move.actor = event->actor;
    if (!allow_fold_move(book, slot, EDITORIAL_PUB_FAILED_STATE, &move)) return;
    store_text(book->texts[slot], EDITORIAL_ERROR_MAX, tail, &book->records[slot].text_bytes);
    book->records[slot].person = event->person; book->records[slot].http_status = event->http_status;
    book->records[slot].outcome = event->outcome; book->records[slot].actor = event->actor;
    book->records[slot].retryable = event->retryable; book->records[slot].state = EDITORIAL_PUB_FAILED_STATE;
    book->records[slot].changed_us = head->time_us;
}

void publications_book_on_pub_unknown(void *state, const ev_head *head, const editorial_pub_unknown *event) {
    publications_book *book = state;
    uint32_t slot;
    if (book == NULL || head == NULL || event == NULL) return;
    clear_pub_pending(book, event->pub_id, PUBLICATIONS_OP_UNKNOWN);
    slot = checked_slot_for(book, event->pub_id, event->channel, publications_check_unknown_fields(event));
    if (slot == PUBLICATIONS_NO_SLOT) return;
    if (book->records[slot].state != EDITORIAL_PUB_IN_FLIGHT_STATE) {
        posting_pub_bump_counter(&book->n_ignored);
        return;
    }
    book->records[slot].call_seq = event->call_seq; book->records[slot].next_check_utc = event->next_check_utc;
    book->records[slot].http_status = event->http_status; book->records[slot].reason = event->reason;
    book->records[slot].checks_done = event->checks_done; book->records[slot].state = EDITORIAL_PUB_UNKNOWN_STATE;
    book->records[slot].changed_us = head->time_us;
}

void publications_book_on_pub_waits_person(void *state, const ev_head *head,
                                           const editorial_pub_waits_person *event, ev_bytes tail) {
    publications_book *book = state;
    uint32_t slot;
    if (book == NULL || head == NULL || event == NULL) return;
    clear_pub_pending(book, event->pub_id, PUBLICATIONS_OP_WAIT);
    slot = checked_slot_for(book, event->pub_id, event->channel, publications_check_wait_fields(event, tail.len));
    if (slot == PUBLICATIONS_NO_SLOT) return;
    if (!posting_pub_wait_allowed_in_fold(&book->records[slot], event->reason)) { posting_pub_bump_counter(&book->n_ignored); return; }
    store_text(book->texts[slot], EDITORIAL_NOTE_MAX, tail, &book->records[slot].text_bytes);
    book->records[slot].call_seq = event->call_seq; book->records[slot].reason = event->reason;
    book->records[slot].state = EDITORIAL_PUB_WAITS_PERSON_STATE; book->records[slot].changed_us = head->time_us;
}

void publications_book_on_address(void *state, const ev_head *head, const channels_address *event, ev_bytes tail) {
    publications_book *book = state; (void)head;
    if (book == NULL || event == NULL || tail.bytes == NULL) return;
    publications_address_put(&book->address_cache, event, tail.bytes, tail.len);
}

void publications_book_on_rejected(void *state, const ev_head *head, const editorial_rejected *event) {
    publications_book *book = state;
    (void)head;
    if (book == NULL || event == NULL) return;
    posting_pub_bump_counter(&book->n_rejected);
}

void publications_book_on_channel_set(void *state, const ev_head *head, const editorial_channel_set *event) {
    publications_book *book = state;
    publications_channel *slot;
    (void)head;
    if (book == NULL || event == NULL || event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX) return;
    if (event->mode < EDITORIAL_MODE_API || event->mode > EDITORIAL_MODE_DESK || event->enabled > 1u) return;
    slot = &book->channels[event->channel - 1u];
    slot->mode_said = posting_channel_mode_by_setting(slot->mode_said, event->mode);
    slot->channel = event->channel; slot->mode = posting_channel_mode_of(slot->mode_said); slot->enabled = event->enabled;
}

void publications_book_on_channel_desc(void *state, const ev_head *head, const editorial_channel_desc *event) {
    publications_book *book = state;
    publications_channel *slot;
    (void)head;
    if (book == NULL || event == NULL || event->channel == 0 || event->channel > EDITORIAL_CHANNELS_MAX) return;
    if (event->mode < EDITORIAL_MODE_API || event->mode > EDITORIAL_MODE_DESK || event->enabled > 1u ||
        event->outcome_class > EDITORIAL_CLASS_DESK) {
        return;
    }
    slot = &book->channels[event->channel - 1u];
    slot->mode_said = posting_channel_mode_by_descriptor(slot->mode_said, event->mode);
    slot->channel = event->channel; slot->mode = posting_channel_mode_of(slot->mode_said); slot->outcome_class = event->outcome_class;
    slot->enabled = event->enabled; slot->has_desc = 1u;
}
