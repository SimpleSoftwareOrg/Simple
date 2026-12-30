#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/uistream/src/uistream_internal.h"

static uint32_t line_end(const uistream_slot *open) {
    for (uint32_t index = 0; index < open->read_len; index++) {
        if (open->read[index] == UISTREAM_NEWLINE) return index;
    }
    return UINT32_MAX;
}

static void consume(uistream_slot *open, uint32_t used) {
    memmove(open->read, open->read + used, open->read_len - used);
    open->read_len -= used;
}

static bool one_line(uistream *stream, uint32_t slot) {
    uistream_slot *open = &stream->slots[slot];
    uint32_t end = line_end(open);
    ui_action head = {.conn = open->conn, .bytes = end};
    drv_push_rc said;
    if (end == UINT32_MAX) return false;
    if (end == 0u) {
        uistream_close(stream, slot, UI_CLOSED_BAD_FRAME);
        return false;
    }
    memcpy(stream->event, &head, sizeof head);
    memcpy(stream->event + sizeof head, open->read, end);
    said = uistream_push(stream, stream->config.kinds.action, UI_ACTION_BYTES + end);
    if (said == DRV_STOPPED) return false;
    uistream_note_line(stream, open, end);
    consume(open, end + 1u);
    return said == DRV_PUSHED;
}

static bool readable(const uistream *stream, uint32_t slot) {
    if (stream->slots[slot].phase != UISTREAM_OPEN || drv_inlet_holding(&stream->inlet)) return false;
    return evhost_is_open(stream->config.host);
}

static void push_lines(uistream *stream, uint32_t slot) {
    bool more = true;
    while (more && readable(stream, slot)) more = one_line(stream, slot);
}

static bool grow(uistream_slot *open, size_t got) {
    uint32_t more = 0;
    if (got > UISTREAM_READ_BYTES - open->read_len || !core_narrow_u32(got, &more)) return false;
    open->read_len += more;
    return true;
}

static bool receive(uistream *stream, uint32_t slot) {
    uistream_slot *open = &stream->slots[slot];
    punix_buf_t room = {.ptr = open->read + open->read_len, .len = UISTREAM_READ_BYTES - open->read_len};
    size_t got = 0u;
    punix_rc_t said;
    if (open->read_len == UISTREAM_READ_BYTES) {
        uistream_close(stream, slot, UI_CLOSED_LINE_TOO_LONG);
        return false;
    }
    said = punix_recv(&stream->listener, slot, room, &got);
    if (said == PUNIX_AGAIN) return false;
    if (said != PUNIX_OK || got == 0u || got > room.len || !grow(open, got)) {
        uistream_close(stream, slot, UI_CLOSED_PEER_GONE);
        return false;
    }
    return true;
}

void uistream_read(uistream *stream, uint32_t slot) {
    for (uint32_t round = 0; round < UISTREAM_RECVS; round++) {
        push_lines(stream, slot);
        if (!readable(stream, slot) || !receive(stream, slot)) return;
    }
    push_lines(stream, slot);
}
