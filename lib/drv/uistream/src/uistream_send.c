#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/uistream/src/uistream_internal.h"

static void compact(uistream_slot *open) {
    if (open->send_start == 0u) return;
    memmove(open->send, open->send + open->send_start, open->send_len - open->send_start);
    open->send_len -= open->send_start;
    open->send_off -= open->send_start;
    open->send_start = 0u;
}

static uint32_t room_of(const uistream_slot *open) {
    if (open->unit_count == UISTREAM_UNITS) return 0u;
    return UI_QUEUE_BYTES - (open->send_len - open->send_off);
}

static void mark_stale(const uistream *stream, uistream_slot *open) {
    if (open->stale != 0u) return;
    open->stale = 1u;
    open->stale_ms = stream->now_ms;
}

static bool queue_unit(uistream *stream, uistream_slot *open, const uistream_ask *ask) {
    if (ask->said == UISTREAM_ROOM) mark_stale(stream, open);
    if (ask->said == UISTREAM_NONE) open->stale = 0u;
    if (ask->said != UISTREAM_UNIT || ask->unit_len > ask->room || ask->unit_len > ask->unit_cap) return false;
    if (open->send_len == 0u) open->drain_ms = stream->now_ms;
    memcpy(open->send + open->send_len, stream->unit, ask->unit_len);
    open->send_len += ask->unit_len;
    uistream_note_queued(stream, open, ask->unit_len);
    return true;
}

void uistream_fill(uistream *stream, uint32_t slot) {
    uistream_slot *open = &stream->slots[slot];
    uistream_ask ask;
    compact(open);
    for (uint32_t round = 0; round < UI_MAX_SURFACES; round++) {
        ask = (uistream_ask){.verb = UISTREAM_NEXT, .slot = slot, .room = room_of(open),
                             .unit = stream->unit, .unit_cap = UISTREAM_UNIT_ROOM};
        uistream_ask_screens(stream, &ask);
        if (!queue_unit(stream, open, &ask)) return;
    }
}

static bool send_some(uistream *stream, uint32_t slot) {
    uistream_slot *open = &stream->slots[slot];
    punix_cbuf_t rest = {.ptr = open->send + open->send_off, .len = open->send_len - open->send_off};
    size_t put = 0u;
    uint32_t moved;
    punix_rc_t said = punix_send(&stream->listener, slot, rest, &put);
    if (said == PUNIX_AGAIN) return false;
    if (said != PUNIX_OK || put > rest.len) {
        uistream_close(stream, slot, UI_CLOSED_SEND_FAILED);
        return false;
    }
    moved = core_at_most_u32(put, UI_QUEUE_BYTES);
    if (moved == 0u) return false;
    open->send_off += moved;
    open->sent += moved;
    open->drain_ms = stream->now_ms;
    uistream_note_sent(stream, open);
    return true;
}

void uistream_flush(uistream *stream, uint32_t slot) {
    uistream_slot *open = &stream->slots[slot];
    for (uint32_t round = 0; round < UISTREAM_SENDS && open->send_off < open->send_len; round++) {
        if (!send_some(stream, slot)) break;
    }
    if (open->phase == UISTREAM_OPEN && open->send_off == open->send_len) {
        open->send_start = 0u;
        open->send_off = 0u;
        open->send_len = 0u;
    }
}

void uistream_check(uistream *stream, uint32_t slot) {
    const uistream_slot *open = &stream->slots[slot];
    uint64_t now = stream->now_ms;
    bool pending = open->send_off < open->send_len;
    if (pending && now >= open->drain_ms && now - open->drain_ms >= UI_STALL_MS) {
        uistream_close(stream, slot, UI_CLOSED_STALLED_WRITE);
        return;
    }
    if (open->stale != 0u && now >= open->stale_ms && now - open->stale_ms >= UI_STALE_MS) {
        uistream_close(stream, slot, UI_CLOSED_STALE_TIMEOUT);
    }
}
