#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/mediaserve/src/mserve_internal.h"

enum { ASKED_MAX = UPLOAD_ASKED_BYTES + UPLOAD_EMAIL_MAX, STATUS_REFUSED_LOW = 400 };

static mserve_flight *free_flight(mserve *driver) {
    for (uint32_t index = 0; index < MSERVE_INBOX; index++) {
        if (!driver->flights[index].used) return &driver->flights[index];
    }
    return NULL;
}

static uint32_t flying(const mserve *driver) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < MSERVE_INBOX; index++) count += driver->flights[index].used ? 1u : 0u;
    return count;
}

void mserve_flights_clear(mserve *driver) {
    for (uint32_t index = 0; index < MSERVE_INBOX; index++) {
        if (driver->flights[index].seen) memset(&driver->flights[index], 0, sizeof driver->flights[index]);
    }
}

static evhost_rc push(mserve *driver, uint16_t kind, const unsigned char *payload, uint32_t len) {
    evhost_input input = {.system = driver->config.kinds.system, .kind = kind, .len = len, .payload = payload};
    evhost_rc pushed = evhost_push(driver->config.host, &input);
    if (pushed != EVHOST_OK && pushed != EVHOST_FULL && driver->dropped < UINT32_MAX) driver->dropped++;
    return pushed;
}

static void launch(mserve_flight *flight, uint16_t kind, uint64_t conn) {
    memset(flight, 0, sizeof *flight);
    flight->conn = conn;
    flight->kind = kind;
    flight->used = true;
}

static bool push_sent(mserve *driver, mserve_flight *flight) {
    unsigned char payload[UPLOAD_SENT_BYTES];
    upload_sent record;
    uint32_t permit = mbook_permit_ended(&driver->permits, &record);
    evhost_rc pushed;
    if (permit == MBOOK_NONE) return false;
    memcpy(payload, &record, sizeof record);
    pushed = push(driver, driver->config.kinds.sent_kind, payload, sizeof payload);
    if (pushed == EVHOST_FULL) return false;
    mbook_permit_free(&driver->permits, permit);
    if (pushed == EVHOST_OK) launch(flight, driver->config.kinds.sent_kind, record.conn);
    return true;
}

static uint32_t oldest_waiting(const mserve *driver) {
    uint32_t found = MSERVE_CONNECTIONS;
    for (uint32_t index = 0; index < MSERVE_CONNECTIONS; index++) {
        const mserve_slot *slot = &driver->slots[index];
        if (slot->phase != MSERVE_ASKING || slot->pushed) continue;
        if (found == MSERVE_CONNECTIONS || slot->conn < driver->slots[found].conn) found = index;
    }
    return found;
}

static uint32_t asked_write(const mserve *driver, const mserve_slot *slot, unsigned char *payload) {
    upload_asked record = {.starts = driver->starts, .conn = slot->conn, .number = slot->request.path.number};
    record.route = slot->request.path.route == MEDIA_ROUTE_EXPORT ? UPLOAD_ASK_EXPORT : UPLOAD_ASK_GET;
    record.email_bytes = slot->request.email_len;
    memcpy(payload, &record, sizeof record);
    memcpy(payload + sizeof record, slot->email.text, slot->email.len);
    return (uint32_t)UPLOAD_ASKED_BYTES + slot->request.email_len;
}

static bool push_asked(mserve *driver, mserve_flight *flight) {
    unsigned char payload[ASKED_MAX];
    uint32_t index = oldest_waiting(driver);
    mserve_slot *slot;
    evhost_rc pushed;
    if (index == MSERVE_CONNECTIONS || mbook_permits_taken(&driver->permits) + flying(driver) >= MBOOK_PERMITS) return false;
    slot = &driver->slots[index];
    pushed = push(driver, driver->config.kinds.asked_kind, payload, asked_write(driver, slot, payload));
    if (pushed == EVHOST_FULL) return false;
    if (pushed != EVHOST_OK) {
        mserve_refuse(driver, index, MEDIA_STATUS_TRY_AGAIN);
        return true;
    }
    slot->pushed = true;
    launch(flight, driver->config.kinds.asked_kind, slot->conn);
    flight->email = slot->email;
    return true;
}

void mserve_push_waiting(mserve *driver) {
    mserve_flight *flight = free_flight(driver);
    while (flight != NULL && push_sent(driver, flight)) flight = free_flight(driver);
    while (flight != NULL && push_asked(driver, flight)) flight = free_flight(driver);
}

static mserve_flight *flight_of(mserve *driver, uint16_t kind, uint64_t conn) {
    for (uint32_t index = 0; index < MSERVE_INBOX; index++) {
        mserve_flight *flight = &driver->flights[index];
        if (flight->used && flight->kind == kind && flight->conn == conn) return flight;
    }
    return NULL;
}

static void take_own(mserve *driver, const evhost_delivery *delivery) {
    uint64_t key[2];
    mserve_flight *flight;
    if (delivery->head.len < sizeof key) return;
    memcpy(key, delivery->payload, sizeof key);
    flight = flight_of(driver, delivery->head.kind, key[1]);
    if (flight == NULL) return;
    flight->seq = delivery->head.seq;
    flight->seen = true;
}

static bool waits(const mserve *driver, uint32_t index) {
    return index < MSERVE_CONNECTIONS && driver->slots[index].phase == MSERVE_ASKING && driver->slots[index].pushed;
}

static void take_refused(mserve *driver, uint64_t cause) {
    for (uint32_t flight = 0; flight < MSERVE_INBOX; flight++) {
        uint32_t index;
        if (!driver->flights[flight].seen || driver->flights[flight].seq != cause) continue;
        index = mserve_find(driver, driver->flights[flight].conn);
        if (waits(driver, index)) mserve_refuse(driver, index, MEDIA_STATUS_TRY_AGAIN);
    }
}

static void take_answer(mserve *driver, const evhost_delivery *delivery) {
    upload_answer record;
    uint32_t index;
    uint16_t status;
    if (delivery->head.len != sizeof record) return;
    memcpy(&record, delivery->payload, sizeof record);
    index = mserve_find(driver, record.conn);
    if (record.starts != driver->starts || !waits(driver, index)) return;
    status = record.status >= STATUS_REFUSED_LOW ? record.status : MEDIA_STATUS_NOT_FOUND;
    if (status == MEDIA_STATUS_NOT_FOUND) {
        mbook_note(&driver->rates, &driver->slots[index].email, MBOOK_ACT_MISS, mserve_now(driver));
    }
    mserve_refuse(driver, index, status);
}

static bool asked_for(const mserve_slot *slot, const upload_serve *serve) {
    uint8_t store = slot->request.path.route == MEDIA_ROUTE_EXPORT ? UPLOAD_STORE_EXPORTS : UPLOAD_STORE_MEDIA;
    return serve->media == slot->request.path.number && serve->store == store;
}

static bool grant_read(mserve *driver, const evhost_delivery *delivery, mbook_grant *grant) {
    const mserve_flight *flight;
    if (delivery->head.len < UPLOAD_SERVE_BYTES) return false;
    memcpy(&grant->serve, delivery->payload, sizeof grant->serve);
    flight = flight_of(driver, driver->config.kinds.asked_kind, grant->serve.conn);
    if (grant->serve.starts != driver->starts || flight == NULL) return false;
    grant->email = flight->email;
    grant->hashes = delivery->payload + UPLOAD_SERVE_BYTES;
    grant->hash_bytes = delivery->head.len - UPLOAD_SERVE_BYTES;
    return true;
}

static void take_serve(mserve *driver, const evhost_delivery *delivery) {
    mbook_grant grant;
    uint32_t permit;
    uint32_t index;
    if (!grant_read(driver, delivery, &grant)) return;
    permit = mbook_permit_open(&driver->permits, &grant, mserve_now(driver));
    index = mserve_find(driver, grant.serve.conn);
    if (!waits(driver, index)) return;
    if (permit == MBOOK_NONE || !asked_for(&driver->slots[index], &grant.serve)) {
        mserve_refuse(driver, index, MEDIA_STATUS_NOT_FOUND);
        return;
    }
    mserve_stream_file(driver, index, permit);
}

static void take_revoked(mserve *driver, const evhost_delivery *delivery) {
    upload_revoked record;
    if (delivery->head.len != sizeof record) return;
    memcpy(&record, delivery->payload, sizeof record);
    if (record.starts == driver->starts) mbook_permit_revoke(&driver->permits, record.conn);
}

static void take_one(mserve *driver, const evhost_delivery *delivery) {
    const mserve_kinds *kinds = &driver->config.kinds;
    if (delivery->head.kind == EV_KIND_STEP_REFUSED) take_refused(driver, delivery->head.cause);
    if (delivery->payload == NULL) return;
    if (delivery->head.kind == kinds->asked_kind || delivery->head.kind == kinds->sent_kind) take_own(driver, delivery);
    if (delivery->head.kind == kinds->answer_kind) take_answer(driver, delivery);
    if (delivery->head.kind == kinds->serve_kind) take_serve(driver, delivery);
    if (delivery->head.kind == kinds->revoked_kind) take_revoked(driver, delivery);
}

bool mserve_take(void *self, const evhost_delivery *delivery) {
    mserve *driver = self;
    if (driver == NULL || delivery == NULL || driver->config.host == NULL) return true;
    if (!delivery->again && delivery->system == driver->config.kinds.system) take_one(driver, delivery);
    return true;
}
