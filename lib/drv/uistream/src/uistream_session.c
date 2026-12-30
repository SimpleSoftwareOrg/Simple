#include <string.h>

#include "lib/base/core/narrow.h"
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

static uint8_t told_reason(uint32_t reason) {
    return reason <= UI_CLOSED_STALE_TIMEOUT ? core_at_most_u8(reason, UI_CLOSED_STALE_TIMEOUT) : UI_CLOSED_UNKNOWN;
}

static void post_notice(uistream *stream, uint32_t slot) {
    uistream_slot *open = &stream->slots[slot];
    ui_closed note = {.conn = open->conn, .sent = open->sent, .drop_bytes = open->drop_bytes,
                      .reason = told_reason(open->reason),
                      .skipped = core_at_most_u8(open->skipped, UINT8_MAX)};
    open->phase = UISTREAM_NOTICE;
    if (drv_inlet_holding(&stream->inlet)) return;
    memcpy(stream->event, &note, sizeof note);
    if (uistream_push(stream, stream->config.kinds.closed, UI_CLOSED_BYTES) == DRV_STOPPED) return;
    memset(open, 0, sizeof *open);
}

void uistream_close(uistream *stream, uint32_t slot, uint32_t reason) {
    uistream_slot *open = &stream->slots[slot];
    punix_drop_conn(&stream->listener, slot);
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

static uistream_who ask_viewer(const uistream *stream, uint32_t slot) {
    const uistream_viewer *viewer = &stream->config.viewer;
    uistream_who who = {.person = 0u};
    if (viewer->person != NULL) who = viewer->person(viewer->context, slot);
    if (who.person == 0u || who.how < UI_HOW_SETTINGS || who.how > UI_HOW_SESSION) return (uistream_who){.person = 0u};
    return who;
}

bool uistream_same_viewer(uistream *stream, uint32_t slot) {
    const uistream_who *was = &stream->slots[slot].who;
    uistream_who who = ask_viewer(stream, slot);
    if (who.person == was->person && who.session == was->session && who.how == was->how) return true;
    uistream_close(stream, slot, UI_CLOSED_UNKNOWN);
    return false;
}

void uistream_reopened(uistream *stream, uint64_t starts) {
    bool again = stream->starts != 0u && stream->starts != starts;
    stream->starts = starts;
    for (uint32_t slot = 0; again && slot < UI_MAX_CONN; slot++) {
        if (stream->slots[slot].phase == UISTREAM_OPEN) uistream_close(stream, slot, UI_CLOSED_SERVER_STOP);
    }
}

static void push_opened(uistream *stream, uint32_t slot) {
    uistream_slot *open = &stream->slots[slot];
    ui_opened note = {.slot = core_at_most_u8(slot, UI_SLOT_LAST)};
    open->conn = (stream->starts << UISTREAM_CONN_SHIFT) | stream->counter;
    stream->counter++;
    note.conn = open->conn;
    memcpy(stream->event, &note, sizeof note);
    uistream_give(stream, stream->config.kinds.opened, UI_OPENED_BYTES);
}

static void push_viewer(uistream *stream, uint32_t slot) {
    uistream_slot *open = &stream->slots[slot];
    ui_viewer note = {.person = open->who.person, .session = open->who.session,
                      .slot = core_at_most_u8(slot, UI_SLOT_LAST),
                      .way = UI_WAY_LOCAL, .how = core_at_most_u8(open->who.how, UI_HOW_SESSION)};
    stream->viewers = stream->viewers % UISTREAM_VIEWER_LAST + 1u;
    open->conn = (stream->starts << UISTREAM_CONN_SHIFT) | ((uint32_t)UI_WAY_LOCAL << UI_WAY_SHIFT) | stream->viewers;
    note.conn = open->conn;
    memcpy(stream->event, &note, sizeof note);
    uistream_give(stream, stream->config.kinds.viewer, UI_VIEWER_BYTES);
}

static void open_slot(uistream *stream, uint32_t slot) {
    uistream_slot *open = &stream->slots[slot];
    memset(open, 0, sizeof *open);
    open->who = ask_viewer(stream, slot);
    open->phase = UISTREAM_OPEN;
    open->drain_ms = stream->now_ms;
    reset_screens(stream, slot);
    if (open->who.person == 0u) push_opened(stream, slot);
    else push_viewer(stream, slot);
}

void uistream_accept(uistream *stream) {
    uint32_t conn = UI_MAX_CONN;
    if (drv_inlet_holding(&stream->inlet) || any_notice(stream)) return;
    if (punix_accept(&stream->listener, &conn) != PUNIX_OK || conn >= UI_MAX_CONN) return;
    open_slot(stream, conn);
}
