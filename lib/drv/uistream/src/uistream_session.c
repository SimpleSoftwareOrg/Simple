#include <string.h>

#include "lib/drv/uistream/src/uistream_internal.h"

static uint32_t take_skipped(uistream *stream, uint32_t slot) {
    uistream_ask ask = {.verb = UISTREAM_SKIPPED, .slot = slot};
    uistream_ask_screens(stream, &ask);
    return ask.skipped;
}

static void reset_screens(uistream *stream, uint32_t slot) {
    uistream_ask ask = {.verb = UISTREAM_RESET, .slot = slot};
    uistream_ask_screens(stream, &ask);
}

static void post_notice(uistream *stream, uint32_t slot) {
    uistream_slot *open = &stream->slots[slot];
    ui_closed note = {.conn = open->conn, .sent = open->sent, .drop_bytes = open->drop_bytes,
                      .reason = open->reason & UINT8_MAX, .skipped = open->skipped & UINT8_MAX};
    open->phase = UISTREAM_NOTICE;
    if (drv_inlet_holding(&stream->inlet)) return;
    memcpy(stream->event, &note, sizeof note);
    if (uistream_push(stream, stream->config.kinds.closed, UI_CLOSED_BYTES) == DRV_STOPPED) return;
    memset(open, 0, sizeof *open);
}

void uistream_close(uistream *stream, uint32_t slot, uint32_t reason) {
    uistream_slot *open = &stream->slots[slot];
    (void)punix_close_conn(&stream->listener, slot);
    open->skipped = take_skipped(stream, slot);
    reset_screens(stream, slot);
    open->reason = reason;
    open->drop_bytes = open->read_len;
    post_notice(stream, slot);
}

void uistream_notices(uistream *stream) {
    for (uint32_t slot = 0; slot < UI_MAX_CONN && evhost_is_open(stream->config.host); slot++) {
        if (stream->slots[slot].phase == UISTREAM_NOTICE) post_notice(stream, slot);
    }
}

static bool any_notice(const uistream *stream) {
    for (uint32_t slot = 0; slot < UI_MAX_CONN; slot++) {
        if (stream->slots[slot].phase == UISTREAM_NOTICE) return true;
    }
    return false;
}

static void open_slot(uistream *stream, uint32_t slot) {
    uistream_slot *open = &stream->slots[slot];
    ui_opened note = {.slot = slot & UINT8_MAX};
    memset(open, 0, sizeof *open);
    open->conn = (stream->starts << UISTREAM_CONN_SHIFT) | stream->counter;
    open->phase = UISTREAM_OPEN;
    open->drain_ms = stream->now_ms;
    stream->counter++;
    reset_screens(stream, slot);
    note.conn = open->conn;
    memcpy(stream->event, &note, sizeof note);
    (void)uistream_push(stream, stream->config.kinds.opened, UI_OPENED_BYTES);
}

void uistream_accept(uistream *stream) {
    uint32_t conn = UI_MAX_CONN;
    if (drv_inlet_holding(&stream->inlet) || any_notice(stream)) return;
    if (punix_accept(&stream->listener, &conn) != PUNIX_OK || conn >= UI_MAX_CONN) return;
    open_slot(stream, conn);
}
