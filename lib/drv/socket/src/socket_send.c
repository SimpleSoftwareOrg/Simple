#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/narrow.h"
#include "lib/drv/socket/src/socket_internal.h"
#include "lib/fmt/httproute/httproute.h"
#include "lib/mod/http/catalog/http_catalog.h"

enum { SOCK_STATUS_FAILED = 500 };

static bool layout_sound(const sock *driver, const evhost_delivery *delivery, http_send *record) {
    if (delivery->payload == NULL || delivery->head.len < sizeof *record) return false;
    memcpy(record, delivery->payload, sizeof *record);
    if (record->bytes > HTTP_SEND_TAIL_MAX || delivery->head.len != sizeof *record + record->bytes) return false;
    if (record->last > 1) return false;
    for (uint32_t index = 0; index < HTTP_SEND_RESERVED_BYTES; index++) {
        if (record->reserved[index] != 0) return false;
    }
    return driver->starts != 0 && record->conn >> SOCK_COUNTER_BITS == driver->starts;
}

static bool span_sound(const http_send *record) {
    uint64_t end = (uint64_t)record->offset + record->bytes;
    if (end > UINT32_MAX) return false;
    if (record->total != 0 && end > record->total) return false;
    return record->last == 0 || record->total == 0 || end == record->total;
}

static bool part_fits(const sock_connection *slot, const http_send *record) {
    uint8_t state = sock_state(slot);
    if (state != SOCK_PHASE_WAITING && state != SOCK_PHASE_SENDING) return false;
    if (sock_has(slot, SOCK_LAST_SEEN)) return false;
    return (uint64_t)slot->sent + slot->send_len == record->offset;
}

static void start_sending(sock *driver, sock_connection *slot) {
    if (sock_state(slot) != SOCK_PHASE_WAITING) return;
    sock_set_state(slot, SOCK_PHASE_SENDING);
    slot->deadline_ms = sock_later(sock_now(driver), SOCK_SEND_MS);
}

static sock_write write_some(sock *driver, uint32_t index) {
    sock_connection *slot = &driver->connections[index];
    size_t taken = 0;
    uint32_t moved;
    plis_rc_t result;
    if (slot->send_len == 0) return SOCK_WRITE_DONE;
    result = plis_send(driver->config.listener, index, (plis_bytes_t){slot->send, slot->send_len}, &taken);
    if (result == PLIS_AGAIN) return SOCK_WRITE_BLOCKED;
    if (result != PLIS_OK || taken == 0 || taken > slot->send_len) return SOCK_WRITE_FAILED;
    moved = core_at_most_u32(taken, slot->send_len);
    memmove(slot->send, slot->send + moved, slot->send_len - moved);
    memset(slot->send + slot->send_len - moved, 0, moved);
    slot->send_len -= moved;
    slot->sent += moved;
    return SOCK_WRITE_PROGRESS;
}

sock_write sock_flush(sock *driver, uint32_t index) {
    sock_write result = write_some(driver, index);
    while (result == SOCK_WRITE_PROGRESS) result = write_some(driver, index);
    return result;
}

static bool wait_writable(sock *driver, uint32_t index) {
    uint64_t now = sock_now(driver);
    uint64_t deadline = driver->connections[index].deadline_ms;
    uint64_t left = deadline > now ? deadline - now : 0;
    if (left == 0) return false;
    return plis_wait_conn(driver->config.listener, index, PLIS_WRITABLE, core_at_most_u32(left, UINT32_MAX)) != PLIS_NET;
}

static bool make_room(sock *driver, uint32_t index, uint32_t need) {
    sock_connection *slot = &driver->connections[index];
    while (SOCK_EVENT_BYTES - slot->send_len < need) {
        sock_write result = sock_flush(driver, index);
        if (result == SOCK_WRITE_FAILED) return false;
        if (result == SOCK_WRITE_BLOCKED && !wait_writable(driver, index)) return false;
    }
    return true;
}

static uint32_t slot_for(sock *driver, const http_send *record) {
    uint32_t index = sock_find(driver, record->conn);
    if (index == SOCK_NONE && driver->dropped < UINT32_MAX) driver->dropped++;
    return index;
}

void sock_take_send(sock *driver, const evhost_delivery *delivery) {
    http_send record;
    uint32_t index;
    sock_connection *slot;
    if (!layout_sound(driver, delivery, &record) || !span_sound(&record)) return;
    index = slot_for(driver, &record);
    if (index == SOCK_NONE) return;
    slot = &driver->connections[index];
    if (!part_fits(slot, &record)) return;
    start_sending(driver, slot);
    if (!make_room(driver, index, record.bytes)) {
        sock_close(driver, index, SOCK_CLOSED_SEND_FAILED);
        return;
    }
    memcpy(slot->send + slot->send_len, delivery->payload + sizeof record, record.bytes);
    slot->send_len += record.bytes;
    if (record.last == 1) slot->phase |= SOCK_LAST_SEEN;
}

void sock_take_received(sock *driver, const evhost_delivery *delivery) {
    bool received = delivery->head.kind == driver->config.kinds.received_kind;
    uint32_t least = received ? sizeof(http_received) : sizeof(http_refused);
    uint64_t conn;
    uint32_t index;
    uint8_t state;
    if (delivery->payload == NULL || delivery->head.len < least || delivery->head.seq == 0) return;
    memcpy(&conn, delivery->payload, sizeof conn);
    index = sock_find(driver, conn);
    if (index == SOCK_NONE) return;
    state = sock_state(&driver->connections[index]);
    if (state != SOCK_PHASE_WAITING && state != SOCK_PHASE_SENDING) return;
    if (driver->connections[index].request_seq == 0) driver->connections[index].request_seq = delivery->head.seq;
}

static void stage_failure(sock *driver, sock_connection *slot) {
    core_buf_t answer;
    if (!core_buf_init(&answer, (char *)slot->send, sizeof slot->send)) return;
    if (!httproute_write_bare(SOCK_STATUS_FAILED, 0, &answer) || core_buf_overflow(&answer)) return;
    start_sending(driver, slot);
    slot->send_len = core_at_most_u32(core_buf_len(&answer), sizeof slot->send);
    slot->phase |= SOCK_LAST_SEEN | SOCK_DRAIN_AFTER;
}

void sock_take_refusal(sock *driver, const ev_head *head) {
    if (head->cause == 0 || head->len < sizeof(ev_step_refused)) return;
    for (uint32_t index = 0; index < SOCK_CONNECTIONS; index++) {
        sock_connection *slot = &driver->connections[index];
        if (slot->request_seq == head->cause && sock_state(slot) == SOCK_PHASE_WAITING) stage_failure(driver, slot);
    }
}

static bool blob_sound(const sock *driver, const evhost_delivery *delivery, http_send_blob *record) {
    if (delivery->payload == NULL || delivery->head.len != sizeof *record) return false;
    memcpy(record, delivery->payload, sizeof *record);
    if (record->reserved != 0 || record->bytes == 0 || record->bytes > HTTP_SEND_BLOB_MAX) return false;
    return driver->starts != 0 && record->conn >> SOCK_COUNTER_BITS == driver->starts;
}

static bool fresh_answer(const sock_connection *slot) {
    uint8_t state = sock_state(slot);
    if (state != SOCK_PHASE_WAITING && state != SOCK_PHASE_SENDING) return false;
    return !sock_has(slot, SOCK_LAST_SEEN) && slot->sent == 0 && slot->send_len == 0;
}

static bool copy_blob(sock *driver, uint32_t index, const unsigned char *blob, uint32_t bytes) {
    sock_connection *slot = &driver->connections[index];
    uint32_t done = 0;
    while (done < bytes) {
        uint32_t chunk = bytes - done < SOCK_EVENT_BYTES ? bytes - done : SOCK_EVENT_BYTES;
        if (!make_room(driver, index, chunk)) return false;
        memcpy(slot->send + slot->send_len, blob + done, chunk);
        slot->send_len += chunk;
        done += chunk;
    }
    return true;
}

static void refuse_blob(sock *driver, sock_connection *slot) {
    if (driver->blobs_refused < UINT32_MAX) driver->blobs_refused++;
    stage_failure(driver, slot);
    slot->phase |= SOCK_BLOB_REFUSED;
}

void sock_take_send_blob(sock *driver, const evhost_delivery *delivery) {
    http_send_blob record;
    const unsigned char *blob = NULL;
    uint32_t bytes = 0;
    uint32_t index = SOCK_NONE;
    if (!blob_sound(driver, delivery, &record)) return;
    index = sock_find(driver, record.conn);
    if (index == SOCK_NONE || !fresh_answer(&driver->connections[index])) return;
    blob = evhost_blob(driver->config.host, record.hash, &bytes);
    if (blob == NULL || bytes != record.bytes) {
        refuse_blob(driver, &driver->connections[index]);
        return;
    }
    start_sending(driver, &driver->connections[index]);
    if (!copy_blob(driver, index, blob, bytes)) {
        sock_close(driver, index, SOCK_CLOSED_SEND_FAILED);
        return;
    }
    driver->connections[index].phase |= SOCK_LAST_SEEN;
}
