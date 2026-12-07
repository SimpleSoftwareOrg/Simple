#include <limits.h>
#include <string.h>

#include "systems/venue/reservations/resv_change/src/resv_change_glue.h"

enum {
    HASH_BYTES = sizeof(uint64_t),
    BYTE_MASK = 0xFF,
    UUID_VERSION_AT = 6,
    UUID_VERSION_KEPT_BITS = 0x0F,
    UUID_VERSION_CUSTOM = 0x80,
    UUID_VARIANT_AT = 8,
    UUID_VARIANT_KEPT_BITS = 0x3F,
    UUID_VARIANT_STANDARD = 0x80
};

static const uint64_t fnv_offset = 0xcbf29ce484222325u;
static const uint64_t fnv_prime = 0x100000001b3u;

static uint64_t fnv_step(uint64_t hash, const uint8_t *bytes, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) hash = (hash ^ bytes[index]) * fnv_prime;
    return hash;
}

static void put_big_endian(uint8_t *out, uint64_t value) {
    for (int index = HASH_BYTES - 1; index >= 0; index--) {
        out[index] = (uint8_t)(value & BYTE_MASK);
        value >>= CHAR_BIT;
    }
}

void resv_change_booking_identity(resv_request *request) {
    uint8_t bytes[sizeof *request];
    uint64_t first;
    uint64_t second;
    memset(request->resv, 0, sizeof request->resv);
    memcpy(bytes, request, sizeof bytes);
    first = fnv_step(fnv_offset, bytes, sizeof bytes);
    second = fnv_step(first, bytes, sizeof bytes);
    put_big_endian(request->resv, first);
    put_big_endian(request->resv + HASH_BYTES, second);
    request->resv[UUID_VERSION_AT] = (uint8_t)((request->resv[UUID_VERSION_AT] & UUID_VERSION_KEPT_BITS) | UUID_VERSION_CUSTOM);
    request->resv[UUID_VARIANT_AT] = (uint8_t)((request->resv[UUID_VARIANT_AT] & UUID_VARIANT_KEPT_BITS) | UUID_VARIANT_STANDARD);
}

static void put_lengths(reservations_requested *event, const uint16_t *lengths) {
    event->name_bytes = lengths[RESERVATIONS_FIELD_NAME - 1];
    event->phone_bytes = lengths[RESERVATIONS_FIELD_PHONE - 1];
    event->email_bytes = lengths[RESERVATIONS_FIELD_EMAIL - 1];
    event->notes_bytes = lengths[RESERVATIONS_FIELD_NOTES - 1];
    event->reason_bytes = lengths[RESERVATIONS_FIELD_REASON - 1];
}

static reservations_requested requested_of(const resv_request *made, const uint16_t *lengths) {
    reservations_requested event;
    memset(&event, 0, sizeof event);
    memcpy(event.resv, made->resv, sizeof event.resv);
    memcpy(event.event, made->event, sizeof event.event);
    memcpy(event.table, made->table, sizeof event.table);
    memcpy(event.lang, made->lang, sizeof event.lang);
    event.person = made->person;
    event.change = made->change;
    event.arrival_min = made->arrival_min;
    event.kind = made->kind;
    event.fields = made->fields;
    event.party = made->party;
    event.texts = made->texts;
    put_lengths(&event, lengths);
    return event;
}

static bool emit_forgotten(ev_out *out, uint32_t change) {
    reservations_forgotten forgotten = {.change = change};
    return change == 0 || resv_change_emit_change_forgotten(out, &forgotten);
}

static bool emit_requested(ev_out *out, const resv_change_ask *ask, const resv_request *made) {
    reservations_requested requested = requested_of(made, ask->lengths);
    unsigned char *tail = resv_change_emit_requested(out, &requested, ask->tail_bytes);
    if (tail == NULL) return false;
    if (ask->tail_bytes > 0) memcpy(tail, ask->tail, ask->tail_bytes);
    ev_commit(out);
    return true;
}

static bool emit_answered(ev_out *out, const reservations_answered *answered) {
    if (resv_change_emit_answered(out, answered, 0) == NULL) return false;
    ev_commit(out);
    return true;
}

static reservations_answered answered_of(const resv_change_ask *ask, const uint8_t *event, uint8_t outcome) {
    reservations_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.call = *ask->call;
    answered.outcome = outcome;
    memcpy(answered.event, event, sizeof answered.event);
    return answered;
}

bool resv_change_accept(ev_out *out, const resv_change_ask *ask, const resv_change_plan *plan) {
    resv_request made = ask->request;
    reservations_answered answered;
    made.change = plan->change;
    memcpy(made.event, plan->event, sizeof made.event);
    if (made.kind == RESERVATIONS_KIND_BOOK) resv_change_booking_identity(&made);
    if (!emit_forgotten(out, plan->forget) || !emit_requested(out, ask, &made)) return false;
    answered = answered_of(ask, made.event, RESERVATIONS_OUTCOME_REQUESTED);
    answered.change = made.change;
    memcpy(answered.reservation, made.resv, sizeof answered.reservation);
    return emit_answered(out, &answered);
}

bool resv_change_refuse(ev_out *out, const resv_change_ask *ask, const resv_change_plan *plan) {
    reservations_rejected rejected;
    reservations_answered answered = answered_of(ask, plan->event, RESERVATIONS_OUTCOME_REFUSED);
    memset(&rejected, 0, sizeof rejected);
    memcpy(rejected.reservation, ask->request.resv, sizeof rejected.reservation);
    rejected.command = RESERVATIONS_COMMAND_REQUEST;
    rejected.reason = plan->reason;
    rejected.field = plan->field;
    answered.reason = plan->reason;
    answered.field = plan->field;
    memcpy(answered.reservation, ask->request.resv, sizeof answered.reservation);
    memcpy(answered.table, plan->table, sizeof answered.table);
    if (!resv_change_emit_rejected(out, &rejected)) return false;
    return emit_answered(out, &answered);
}
