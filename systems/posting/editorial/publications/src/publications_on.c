#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/publications/src/publications_glue.h"

static publications_emitted *get_scratch(ev_out *out) {
    uint32_t bytes = 0;
    publications_desk_scratch *room = ev_scratch(out, &bytes);
    if (room == NULL || bytes < sizeof *room) return NULL;
    return &room->emitted;
}

static ev_bytes read_tail(const ev_view *view) {
    uint32_t bytes = 0;
    const unsigned char *ptr = ev_view_tail(view, &bytes);
    return (ev_bytes){.bytes = ptr, .len = bytes};
}

static bool valid_tail(uint32_t expected, ev_bytes tail) {
    return tail.len == expected && (tail.len == 0 || tail.bytes != NULL);
}

static publications_move make_move(const ev_head *head, uint8_t actor) {
    publications_move move;
    memset(&move, 0, sizeof move);
    move.time_us = head->time_us;
    move.actor = actor;
    return move;
}

static void emit_reject(ev_out *out, const uint8_t subject[EDITORIAL_ID_BYTES], uint8_t reason) {
    editorial_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    if (subject != NULL) memcpy(rejected.subject, subject, EDITORIAL_ID_BYTES);
    rejected.reason = reason;
    (void)publications_emit_rejected(out, &rejected);
}

static unsigned char *reserve_live(ev_out *out, const publications_emitted *emitted, uint32_t *fixed) {
    editorial_pub_live body;
    *fixed = EDITORIAL_PUB_LIVE_BYTES;
    memcpy(&body, emitted->payload, sizeof body);
    return publications_emit_pub_live(out, &body, emitted->len - *fixed);
}

static unsigned char *reserve_tailed_pub(ev_out *out, const publications_emitted *emitted, uint32_t *fixed) {
    if (emitted->kind == EDITORIAL_PUB_LIVE && emitted->len >= EDITORIAL_PUB_LIVE_BYTES) {
        return reserve_live(out, emitted, fixed);
    }
    if (emitted->kind == EDITORIAL_PUB_FAILED && emitted->len >= EDITORIAL_PUB_FAILED_BYTES) {
        editorial_pub_failed body;
        *fixed = EDITORIAL_PUB_FAILED_BYTES;
        memcpy(&body, emitted->payload, sizeof body);
        return publications_emit_pub_failed(out, &body, emitted->len - *fixed);
    }
    if (emitted->kind == EDITORIAL_PUB_WAITS_PERSON && emitted->len >= EDITORIAL_PUB_WAITS_PERSON_BYTES) {
        editorial_pub_waits_person body;
        *fixed = EDITORIAL_PUB_WAITS_PERSON_BYTES;
        memcpy(&body, emitted->payload, sizeof body);
        return publications_emit_pub_waits_person(out, &body, emitted->len - *fixed);
    }
    return NULL;
}

static void emit_tailed_pub(ev_out *out, const publications_emitted *emitted) {
    unsigned char *slot;
    uint32_t fixed = 0;
    if (emitted->kind == EDITORIAL_REJECTED && emitted->len == EDITORIAL_REJECTED_BYTES) {
        editorial_rejected rejected;
        memcpy(&rejected, emitted->payload, sizeof rejected);
        (void)publications_emit_rejected(out, &rejected);
        return;
    }
    slot = reserve_tailed_pub(out, emitted, &fixed);
    if (slot == NULL) return;
    if (emitted->len > fixed) memcpy(slot, emitted->payload + fixed, emitted->len - fixed);
    ev_commit(out);
}

static void emit_fixed_pub(ev_out *out, const publications_emitted *emitted) {
    if (emitted->kind == EDITORIAL_REJECTED && emitted->len == EDITORIAL_REJECTED_BYTES) {
        editorial_rejected body;
        memcpy(&body, emitted->payload, sizeof body);
        (void)publications_emit_rejected(out, &body);
    } else if (emitted->kind == EDITORIAL_PUB_DUE && emitted->len == EDITORIAL_PUB_DUE_BYTES) {
        editorial_pub_due body;
        memcpy(&body, emitted->payload, sizeof body);
        (void)publications_emit_pub_due(out, &body);
    } else if (emitted->kind == EDITORIAL_PUB_IN_FLIGHT && emitted->len == EDITORIAL_PUB_IN_FLIGHT_BYTES) {
        editorial_pub_in_flight body;
        memcpy(&body, emitted->payload, sizeof body);
        (void)publications_emit_pub_in_flight(out, &body);
    } else if (emitted->kind == EDITORIAL_PUB_UNKNOWN && emitted->len == EDITORIAL_PUB_UNKNOWN_BYTES) {
        editorial_pub_unknown body;
        memcpy(&body, emitted->payload, sizeof body);
        (void)publications_emit_pub_unknown(out, &body);
    }
}

static void fill_due(editorial_pub_due *due, const editorial_pub_due_wanted *event) {
    memset(due, 0, sizeof *due); memcpy(due->pub_id, event->pub_id, EDITORIAL_ID_BYTES);
    memcpy(due->post_id, event->post_id, EDITORIAL_ID_BYTES);
    due->due_utc = event->due_utc; due->revision = event->revision;
    due->attempt = event->attempt; due->channel = event->channel; due->mode = event->mode;
}

void publications_on_pub_due_checked(const ev_view *view, const ev_head *head,
                                     const editorial_pub_due_wanted *event, ev_out *out) {
    const publications_book *book = publications_read_book(view);
    publications_emitted *room = get_scratch(out);
    publications_move move = make_move(head, event->actor);
    editorial_pub_due due;
    if (book == NULL || room == NULL) return;
    if (!publications_all_zero(event->reserved, sizeof event->reserved)) {
        emit_reject(out, event->pub_id, EDITORIAL_REJECTED_BAD_RULE);
        return;
    }
    fill_due(&due, event);
    if (publications_apply_due(book, &move, &due, room) == PUB_REASON_DUPLICATE) return;
    emit_fixed_pub(out, room);
}

static void fill_flight(editorial_pub_in_flight *flight, const editorial_pub_flight_report *event) {
    memset(flight, 0, sizeof *flight); memcpy(flight->pub_id, event->pub_id, EDITORIAL_ID_BYTES);
    flight->call_seq = event->call_seq; flight->deadline_utc = event->deadline_utc;
    flight->call = event->call; flight->attempt = event->attempt;
    flight->channel = event->channel; flight->actor = event->actor;
}

void publications_on_pub_flight_report(const ev_view *view, const ev_head *head,
                                       const editorial_pub_flight_report *event, ev_out *out) {
    const publications_book *book = publications_read_book(view);
    publications_emitted *room = get_scratch(out);
    publications_move move = make_move(head, event->sender);
    editorial_pub_in_flight flight;
    if (book == NULL || room == NULL) return;
    if (!publications_all_zero(event->reserved, sizeof event->reserved)) {
        emit_reject(out, event->pub_id, EDITORIAL_REJECTED_BAD_RULE);
        return;
    }
    fill_flight(&flight, event);
    (void)publications_apply_in_flight(book, &move, &flight, room);
    emit_fixed_pub(out, room);
}

static void fill_live(editorial_pub_live *live, const editorial_pub_live_report *event) {
    memset(live, 0, sizeof *live); memcpy(live->pub_id, event->pub_id, EDITORIAL_ID_BYTES);
    live->live_utc = event->live_utc; live->person = event->person;
    live->remote_id_bytes = event->remote_id_bytes; live->url_bytes = event->url_bytes;
    live->channel = event->channel; live->actor = event->actor; live->confirmed = event->confirmed;
}

void publications_on_pub_live_report(const ev_view *view, const ev_head *head,
                                     const editorial_pub_live_report *event, ev_out *out) {
    const publications_book *book = publications_read_book(view);
    publications_emitted *room = get_scratch(out);
    ev_bytes tail = read_tail(view);
    publications_move move = make_move(head, event->sender);
    editorial_pub_live live;
    publications_live_input input;
    uint32_t expected = (uint32_t)event->remote_id_bytes + event->url_bytes;
    if (book == NULL || room == NULL) return;
    if (!valid_tail(expected, tail) || !publications_all_zero(event->reserved, sizeof event->reserved)) {
        emit_reject(out, event->pub_id, EDITORIAL_REJECTED_BAD_RULE);
        return;
    }
    fill_live(&live, event);
    input.event = &live;
    input.remote_id = (ev_bytes){.bytes = tail.bytes, .len = event->remote_id_bytes};
    input.url = (ev_bytes){.bytes = tail.bytes != NULL ? tail.bytes + event->remote_id_bytes : NULL, .len = event->url_bytes};
    (void)publications_apply_live(book, &move, &input, room);
    emit_tailed_pub(out, room);
}

static bool confirmed_fields_ok(const channels_confirmed *event, ev_bytes tail) {
    if (event->channel < 1u || event->channel > EDITORIAL_CHANNELS_MAX) return false;
    if (!valid_tail(event->remote_id_bytes, tail)) return false;
    return publications_all_zero(event->reserved, sizeof event->reserved);
}

static void fill_confirmed_live(editorial_pub_live *live, const channels_confirmed *event, uint16_t url_bytes) {
    memset(live, 0, sizeof *live); memcpy(live->pub_id, event->pub_id, EDITORIAL_ID_BYTES);
    live->live_utc = event->confirmed_utc; live->remote_id_bytes = event->remote_id_bytes;
    live->url_bytes = url_bytes; live->channel = event->channel; live->actor = EDITORIAL_PUB_ACTOR_SYSTEM; live->confirmed = 1u;
}

void publications_on_chan_confirmed(const ev_view *view, const ev_head *head, const channels_confirmed *event,
                                    ev_out *out) {
    const publications_book *book = publications_read_book(view); publications_emitted *room = get_scratch(out);
    publications_move move = make_move(head, EDITORIAL_PUB_ACTOR_SYSTEM); editorial_pub_live live;
    publications_live_input input; ev_bytes tail = read_tail(view);
    channels_address_slice slice;
    if (book == NULL || room == NULL || event == NULL) return;
    if (!confirmed_fields_ok(event, tail)) { emit_reject(out, event->pub_id, EDITORIAL_REJECTED_BAD_RULE); return; }
    slice = channels_address_cache_get(&book->address_cache, event->pub_id, event->channel);
    fill_confirmed_live(&live, event, slice.bytes);
    input = (publications_live_input){.event = &live, .remote_id = tail,
                                      .url = {.bytes = slice.url, .len = slice.bytes, .reserved = 0}};
    (void)publications_apply_live(book, &move, &input, room);
    emit_tailed_pub(out, room);
}

static void fill_failed(editorial_pub_failed *failed, const editorial_pub_failed_report *event) {
    memset(failed, 0, sizeof *failed); memcpy(failed->pub_id, event->pub_id, EDITORIAL_ID_BYTES);
    failed->person = event->person; failed->http_status = event->http_status;
    failed->error_bytes = event->error_bytes; failed->channel = event->channel;
    failed->outcome = event->outcome; failed->actor = event->actor; failed->retryable = event->retryable;
}

void publications_on_pub_failed_report(const ev_view *view, const ev_head *head,
                                       const editorial_pub_failed_report *event, ev_out *out) {
    const publications_book *book = publications_read_book(view);
    publications_emitted *room = get_scratch(out);
    ev_bytes tail = read_tail(view);
    publications_move move = make_move(head, event->sender);
    editorial_pub_failed failed;
    publications_failed_input input;
    if (book == NULL || room == NULL) return;
    if (!valid_tail(event->error_bytes, tail) || !publications_all_zero(event->reserved, sizeof event->reserved)) {
        emit_reject(out, event->pub_id, EDITORIAL_REJECTED_BAD_RULE);
        return;
    }
    fill_failed(&failed, event);
    input = (publications_failed_input){.event = &failed, .error = tail};
    (void)publications_apply_failed(book, &move, &input, room);
    emit_tailed_pub(out, room);
}

static void fill_unknown(editorial_pub_unknown *unknown, const editorial_pub_unknown_report *event) {
    memset(unknown, 0, sizeof *unknown); memcpy(unknown->pub_id, event->pub_id, EDITORIAL_ID_BYTES);
    unknown->call_seq = event->call_seq; unknown->next_check_utc = event->next_check_utc;
    unknown->http_status = event->http_status; unknown->channel = event->channel;
    unknown->reason = event->reason; unknown->checks_done = event->checks_done;
}

void publications_on_pub_unknown_report(const ev_view *view, const ev_head *head,
                                        const editorial_pub_unknown_report *event, ev_out *out) {
    const publications_book *book = publications_read_book(view);
    publications_emitted *room = get_scratch(out);
    publications_move move = make_move(head, event->sender);
    editorial_pub_unknown unknown;
    if (book == NULL || room == NULL) return;
    if (!publications_all_zero(event->reserved, sizeof event->reserved)) {
        emit_reject(out, event->pub_id, EDITORIAL_REJECTED_BAD_RULE);
        return;
    }
    fill_unknown(&unknown, event);
    (void)publications_apply_unknown(book, &move, &unknown, room);
    emit_fixed_pub(out, room);
}

static void fill_wait(editorial_pub_waits_person *wait, const editorial_pub_wait_report *event) {
    memset(wait, 0, sizeof *wait); memcpy(wait->pub_id, event->pub_id, EDITORIAL_ID_BYTES);
    wait->call_seq = event->call_seq; wait->note_bytes = event->note_bytes;
    wait->channel = event->channel; wait->reason = event->reason;
}

void publications_on_pub_wait_report(const ev_view *view, const ev_head *head,
                                     const editorial_pub_wait_report *event, ev_out *out) {
    const publications_book *book = publications_read_book(view);
    publications_emitted *room = get_scratch(out);
    ev_bytes tail = read_tail(view);
    publications_move move = make_move(head, event->sender);
    editorial_pub_waits_person wait;
    publications_wait_input input;
    if (book == NULL || room == NULL) return;
    if (!valid_tail(event->note_bytes, tail) || !publications_all_zero(event->reserved, sizeof event->reserved)) {
        emit_reject(out, event->pub_id, EDITORIAL_REJECTED_BAD_RULE);
        return;
    }
    fill_wait(&wait, event);
    input = (publications_wait_input){.event = &wait, .note = tail};
    (void)publications_apply_waits_person(book, &move, &input, room);
    emit_tailed_pub(out, room);
}
