#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/publications/src/publications_glue.h"

static void write_fixed(publications_emitted *emitted, uint16_t kind, const void *event, uint32_t len) {
    if (emitted == NULL) return;
    memset(emitted, 0, sizeof *emitted);
    if (len > sizeof emitted->payload) return;
    emitted->kind = kind; emitted->len = len; memcpy(emitted->payload, event, len);
}

static publications_reason write_refusal(publications_emitted *emitted, const uint8_t subject[EDITORIAL_ID_BYTES],
                                         publications_reason reason) {
    editorial_rejected event;
    if (emitted != NULL) {
        memset(&event, 0, sizeof event);
        if (subject != NULL) memcpy(event.subject, subject, EDITORIAL_ID_BYTES);
        event.reason = publications_catalog_reason(reason);
        write_fixed(emitted, EDITORIAL_REJECTED, &event, sizeof event);
    }
    return reason;
}

static void write_live_event(publications_emitted *emitted, const publications_live_input *input) {
    uint32_t remote_len = input->event->remote_id_bytes;
    uint32_t url_len = input->event->url_bytes;
    uint32_t total = EDITORIAL_PUB_LIVE_BYTES + remote_len + url_len;
    if (emitted == NULL || total > sizeof emitted->payload) return;
    memset(emitted, 0, sizeof *emitted); emitted->kind = EDITORIAL_PUB_LIVE; emitted->len = total;
    memcpy(emitted->payload, input->event, sizeof *input->event);
    if (remote_len > 0) memcpy(emitted->payload + EDITORIAL_PUB_LIVE_BYTES, input->remote_id.bytes, remote_len);
    if (url_len > 0) memcpy(emitted->payload + EDITORIAL_PUB_LIVE_BYTES + remote_len, input->url.bytes, url_len);
}

static void write_failed_event(publications_emitted *emitted, const publications_failed_input *input) {
    uint32_t error_len = input->event->error_bytes;
    uint32_t total = EDITORIAL_PUB_FAILED_BYTES + error_len;
    if (emitted == NULL || total > sizeof emitted->payload) return;
    memset(emitted, 0, sizeof *emitted); emitted->kind = EDITORIAL_PUB_FAILED; emitted->len = total;
    memcpy(emitted->payload, input->event, sizeof *input->event);
    if (error_len > 0) memcpy(emitted->payload + EDITORIAL_PUB_FAILED_BYTES, input->error.bytes, error_len);
}

static void write_wait_event(publications_emitted *emitted, const publications_wait_input *input) {
    uint32_t note_len = input->event->note_bytes;
    uint32_t total = EDITORIAL_PUB_WAITS_PERSON_BYTES + note_len;
    if (emitted == NULL || total > sizeof emitted->payload) return;
    memset(emitted, 0, sizeof *emitted); emitted->kind = EDITORIAL_PUB_WAITS_PERSON; emitted->len = total;
    memcpy(emitted->payload, input->event, sizeof *input->event);
    if (note_len > 0) memcpy(emitted->payload + EDITORIAL_PUB_WAITS_PERSON_BYTES, input->note.bytes, note_len);
}

static bool bytes_present(ev_bytes slice) {
    return slice.len == 0 || slice.bytes != NULL;
}

static publications_reason lookup_for_channel(const publications_book *book, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                              uint8_t channel, uint32_t *out_slot) {
    uint32_t slot = publications_find_slot(book, pub_id);
    if (slot == PUBLICATIONS_NO_SLOT) return PUB_REASON_NOT_FOUND;
    if (book->records[slot].channel != channel) return PUB_REASON_CHANNEL_MISMATCH;
    *out_slot = slot;
    return PUB_REASON_OK;
}

static bool prepare_due_key(const editorial_pub_due *event, editorial_pub_due *checked) {
    uint8_t key[EDITORIAL_ID_BYTES];
    *checked = *event;
    if (!publications_key(event->post_id, event->revision, event->channel, key)) return false;
    if (!publications_all_zero(event->pub_id, EDITORIAL_ID_BYTES) &&
        memcmp(event->pub_id, key, EDITORIAL_ID_BYTES) != 0) {
        return false;
    }
    memcpy(checked->pub_id, key, EDITORIAL_ID_BYTES);
    return true;
}

static editorial_pub_due existing_due_of(const publications_record *record) {
    editorial_pub_due due;
    memset(&due, 0, sizeof due);
    memcpy(due.pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    memcpy(due.post_id, record->post_id, EDITORIAL_ID_BYTES);
    due.due_utc = record->due_utc; due.revision = record->revision;
    due.attempt = record->attempt; due.channel = record->channel; due.mode = record->mode;
    return due;
}

static publications_reason apply_existing_due(const publications_record *record, const publications_move *move,
                                              const editorial_pub_due *checked, publications_emitted *emitted) {
    publications_transition step = {.from_state = record->state, .to_state = EDITORIAL_PUB_DUE_STATE,
                                    .actor = move->actor, .mode = record->mode, .retryable = record->retryable};
    publications_reason reason;
    if (record->state == EDITORIAL_PUB_DUE_STATE && move->actor == EDITORIAL_PUB_ACTOR_SYSTEM) {
        editorial_pub_due first = existing_due_of(record);
        write_fixed(emitted, EDITORIAL_PUB_DUE, &first, sizeof first);
        return PUB_REASON_DUPLICATE;
    }
    reason = publications_check_transition(&step);
    if (reason != PUB_REASON_OK) return write_refusal(emitted, checked->pub_id, reason);
    write_fixed(emitted, EDITORIAL_PUB_DUE, checked, sizeof *checked);
    return PUB_REASON_OK;
}

static publications_reason apply_new_due(const publications_book *book, const publications_move *move,
                                         const editorial_pub_due *checked, publications_emitted *emitted) {
    if (move->actor == EDITORIAL_PUB_ACTOR_WORKER) {
        return write_refusal(emitted, checked->pub_id, PUB_REASON_WORKER_FORBIDDEN);
    }
    if (move->actor != EDITORIAL_PUB_ACTOR_SYSTEM) return write_refusal(emitted, checked->pub_id, PUB_REASON_BAD_ACTOR);
    if (publications_safe_count(book) >= PUBLICATIONS_CAP) return write_refusal(emitted, checked->pub_id, PUB_REASON_FULL);
    write_fixed(emitted, EDITORIAL_PUB_DUE, checked, sizeof *checked);
    return PUB_REASON_OK;
}

publications_reason publications_apply_due(const publications_book *book, const publications_move *move,
                                           const editorial_pub_due *event, publications_emitted *emitted) {
    editorial_pub_due checked;
    publications_reason reason;
    uint32_t slot;
    if (book == NULL || move == NULL || event == NULL) return write_refusal(emitted, NULL, PUB_REASON_BAD_ARG);
    reason = publications_check_due_fields(event);
    if (reason != PUB_REASON_OK) return write_refusal(emitted, event->pub_id, reason);
    if (!prepare_due_key(event, &checked)) return write_refusal(emitted, event->pub_id, PUB_REASON_BAD_KEY);
    slot = publications_find_slot(book, checked.pub_id);
    if (slot != PUBLICATIONS_NO_SLOT) return apply_existing_due(&book->records[slot], move, &checked, emitted);
    return apply_new_due(book, move, &checked, emitted);
}

static publications_reason check_move_step(const publications_record *record, uint8_t to_state,
                                           uint8_t actor, uint8_t confirmed) {
    publications_transition step = {.from_state = record->state, .to_state = to_state, .actor = actor,
                                    .mode = record->mode, .retryable = record->retryable, .confirmed = confirmed};
    return publications_check_transition(&step);
}

publications_reason publications_apply_in_flight(const publications_book *book, const publications_move *move,
                                                 const editorial_pub_in_flight *event, publications_emitted *emitted) {
    uint32_t slot = 0;
    publications_reason reason;
    if (book == NULL || move == NULL || event == NULL) return write_refusal(emitted, NULL, PUB_REASON_BAD_ARG);
    reason = publications_check_flight_fields(event);
    if (reason == PUB_REASON_OK) reason = lookup_for_channel(book, event->pub_id, event->channel, &slot);
    if (reason == PUB_REASON_OK) reason = check_move_step(&book->records[slot], EDITORIAL_PUB_IN_FLIGHT_STATE, move->actor, 0);
    if (reason != PUB_REASON_OK) return write_refusal(emitted, event->pub_id, reason);
    write_fixed(emitted, EDITORIAL_PUB_IN_FLIGHT, event, sizeof *event);
    return PUB_REASON_OK;
}

static publications_reason validate_live_input(const publications_live_input *input, uint8_t actor) {
    uint32_t tail_bytes;
    publications_reason reason;
    if (!bytes_present(input->remote_id) || !bytes_present(input->url)) return PUB_REASON_BAD_ARG;
    if (input->remote_id.len > EDITORIAL_REMOTE_ID_MAX || input->url.len > EDITORIAL_URL_MAX) return PUB_REASON_TOO_LONG;
    tail_bytes = input->remote_id.len + input->url.len;
    reason = publications_check_live_fields(input->event, tail_bytes);
    if (reason != PUB_REASON_OK) return reason;
    return input->event->actor == actor ? PUB_REASON_OK : PUB_REASON_BAD_ACTOR;
}

publications_reason publications_apply_live(const publications_book *book, const publications_move *move,
                                            const publications_live_input *input, publications_emitted *emitted) {
    uint32_t slot = 0;
    publications_reason reason;
    if (book == NULL || move == NULL || input == NULL || input->event == NULL) {
        return write_refusal(emitted, NULL, PUB_REASON_BAD_ARG);
    }
    reason = validate_live_input(input, move->actor);
    if (reason == PUB_REASON_OK) reason = lookup_for_channel(book, input->event->pub_id, input->event->channel, &slot);
    if (reason == PUB_REASON_OK) {
        reason = check_move_step(&book->records[slot], EDITORIAL_PUB_LIVE_STATE, move->actor, input->event->confirmed);
    }
    if (reason != PUB_REASON_OK) return write_refusal(emitted, input->event->pub_id, reason);
    write_live_event(emitted, input);
    return PUB_REASON_OK;
}

static publications_reason validate_failed_input(const publications_failed_input *input, uint8_t actor) {
    publications_reason reason;
    if (!bytes_present(input->error)) return PUB_REASON_BAD_ARG;
    reason = publications_check_failed_fields(input->event, input->error.len);
    if (reason != PUB_REASON_OK) return reason;
    return input->event->actor == actor ? PUB_REASON_OK : PUB_REASON_BAD_ACTOR;
}

publications_reason publications_apply_failed(const publications_book *book, const publications_move *move,
                                              const publications_failed_input *input, publications_emitted *emitted) {
    uint32_t slot = 0;
    publications_reason reason;
    if (book == NULL || move == NULL || input == NULL || input->event == NULL) {
        return write_refusal(emitted, NULL, PUB_REASON_BAD_ARG);
    }
    reason = validate_failed_input(input, move->actor);
    if (reason == PUB_REASON_OK) reason = lookup_for_channel(book, input->event->pub_id, input->event->channel, &slot);
    if (reason == PUB_REASON_OK) reason = check_move_step(&book->records[slot], EDITORIAL_PUB_FAILED_STATE, move->actor, 0);
    if (reason != PUB_REASON_OK) return write_refusal(emitted, input->event->pub_id, reason);
    write_failed_event(emitted, input);
    return PUB_REASON_OK;
}

publications_reason publications_apply_unknown(const publications_book *book, const publications_move *move,
                                               const editorial_pub_unknown *event, publications_emitted *emitted) {
    uint32_t slot = 0;
    publications_reason reason;
    if (book == NULL || move == NULL || event == NULL) return write_refusal(emitted, NULL, PUB_REASON_BAD_ARG);
    reason = publications_check_unknown_fields(event);
    if (reason == PUB_REASON_OK) reason = lookup_for_channel(book, event->pub_id, event->channel, &slot);
    if (reason == PUB_REASON_OK) reason = check_move_step(&book->records[slot], EDITORIAL_PUB_UNKNOWN_STATE, move->actor, 0);
    if (reason != PUB_REASON_OK) return write_refusal(emitted, event->pub_id, reason);
    write_fixed(emitted, EDITORIAL_PUB_UNKNOWN, event, sizeof *event);
    return PUB_REASON_OK;
}

publications_reason publications_apply_waits_person(const publications_book *book, const publications_move *move,
                                                    const publications_wait_input *input, publications_emitted *emitted) {
    uint32_t slot = 0; publications_reason reason; publications_transition step;
    if (book == NULL || move == NULL || input == NULL || input->event == NULL) return write_refusal(emitted, NULL, PUB_REASON_BAD_ARG);
    reason = bytes_present(input->note) ? publications_check_wait_fields(input->event, input->note.len) : PUB_REASON_BAD_ARG;
    if (reason == PUB_REASON_OK) reason = lookup_for_channel(book, input->event->pub_id, input->event->channel, &slot);
    if (reason == PUB_REASON_OK) {
        step = (publications_transition){.from_state = book->records[slot].state, .to_state = EDITORIAL_PUB_WAITS_PERSON_STATE,
                                         .actor = move->actor, .mode = book->records[slot].mode, .reason = input->event->reason};
        reason = publications_check_transition(&step);
    }
    if (reason != PUB_REASON_OK) return write_refusal(emitted, input->event->pub_id, reason);
    write_wait_event(emitted, input); return PUB_REASON_OK;
}
