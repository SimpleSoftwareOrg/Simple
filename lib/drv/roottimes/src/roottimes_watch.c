#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/roottimes/src/roottimes_internal.h"
#include "lib/mod/http/catalog/http_catalog.h"

enum { ANSWERED_WELL = 200 };

static const endpoints_state *table_of(root_memory *memory) {
    return root_state_named(memory, memory->access.endpoints_selector, sizeof(endpoints_state));
}

static void outside_told(void *context, bool begins) {
    root_times *watch = context;
    if (begins) {
        watch->was = reqtime_enter(&watch->times.book, REQTIME_OUTSIDE);
    } else {
        reqtime_leave(&watch->times.book, watch->was);
    }
}

static core_str_t body_of(const evhost_delivery *delivery, uint64_t *conn) {
    http_received event;
    uint64_t start = sizeof event;
    if (delivery->head.len < sizeof event) return (core_str_t){NULL, 0};
    memcpy(&event, delivery->payload, sizeof event);
    *conn = event.conn;
    start += (uint64_t)event.path_bytes + event.kid_bytes + event.email_bytes + event.claim_bytes;
    start += (uint64_t)event.version_bytes + event.method_bytes + event.name_bytes;
    if (start + event.body_bytes > delivery->head.len) return (core_str_t){NULL, 0};
    return (core_str_t){(const char *)delivery->payload + start, event.body_bytes};
}

static void note_call(root_memory *memory, uint64_t conn, core_str_t body) {
    root_times *watch = &memory->times;
    char room[TIMEROW_NAME_BYTES * 4];
    root_times_asked asked;
    core_buf_t name;
    for (uint32_t index = 0; index < SOCK_CONNECTIONS; index++) {
        if (memory->sockets.connections[index].conn != conn) continue;
        CORE_BUF_START(&name, room);
        root_times_read(body, &asked);
        root_times_name(table_of(memory), &asked, &name);
        reqtime_begun(watch->calls, index, &watch->times.turn.part);
        reqtime_named(watch->calls, index, core_buf_str(&name));
        return;
    }
}

bool root_times_deliver(const evhost_outlet *outlet, const evhost_delivery *delivery) {
    root_memory *memory = outlet->context;
    const sock_kinds *kinds = &memory->wiring.sockets;
    uint64_t conn = 0;
    if (memory->times.running && delivery->system == kinds->system && delivery->head.kind == kinds->received_kind) {
        core_str_t body = body_of(delivery, &conn);
        if (conn != 0) note_call(memory, conn, body);
    }
    return drvloop_take(&memory->loop, delivery);
}

static void put_press(root_memory *memory, uint32_t handle, core_buf_t *name) {
    const pageserve_slot *slot = &memory->pages.server.slots[handle];
    const pageserve_press_room *room;
    if (slot->place >= PAGESERVE_PRESS_PLACES) return;
    room = &memory->pages.server.press_rooms[slot->place];
    root_times_tap_name(table_of(memory), (core_str_t){.ptr = room->parsed.tap, .len = room->parsed.tap_len}, name);
}

static core_str_t look_name(const root_memory *memory, uint32_t handle) {
    const pageserve_asks *asks = &memory->pages.server.config.asks;
    if (asks->turn_to != NULL) asks->turn_to(asks->context, memory->pages.server.slots[handle].place);
    return asks->page_name(asks->context);
}

static void note_page(root_memory *memory, uint32_t handle) {
    root_times *watch = &memory->times;
    const pageserve_slot *slot = &memory->pages.server.slots[handle];
    char room[TIMEROW_NAME_BYTES * 4];
    core_buf_t name;
    if (watch->noted[handle] == slot->order) return;
    watch->noted[handle] = slot->order;
    CORE_BUF_START(&name, room);
    if (slot->press) put_press(memory, handle, &name);
    if (!slot->press) core_buf_put_str(&name, look_name(memory, handle));
    reqtime_begun(watch->pages, handle, &watch->times.turn.part);
    reqtime_named(watch->pages, handle, core_buf_str(&name));
}

void root_times_note_pages(root_memory *memory) {
    if (!memory->pages.listening) return;
    for (uint32_t handle = 0; handle < PAGESERVE_CONNECTIONS; handle++) {
        if (memory->pages.server.slots[handle].phase == PAGESERVE_WORKING) note_page(memory, handle);
    }
}

static void name_page(void *context, uint32_t handle, uint16_t status) {
    root_memory *memory = context;
    const pageserve_slot *slot;
    if (handle >= PAGESERVE_CONNECTIONS || status != ANSWERED_WELL) return;
    slot = &memory->pages.server.slots[handle];
    if (!slot->press && slot->target.address_len > 0) note_page(memory, handle);
}

void root_times_watch(root_memory *memory) {
    memory->counter.watch = (root_counter_watch){.context = &memory->times, .told = outside_told};
    reqtime_ask_name(memory->times.pages, &(reqtime_namer){.context = memory, .name = name_page});
}
