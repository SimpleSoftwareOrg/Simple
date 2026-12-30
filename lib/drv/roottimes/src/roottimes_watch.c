#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/roottimes/src/roottimes_internal.h"
#include "lib/mod/http/catalog/http_catalog.h"

static const endpoints_state *table_of(root_memory *memory) {
    return root_state_named(memory, memory->access.endpoints_selector, sizeof(endpoints_state));
}

static https_outcome times_exchange(void *context, const root_asked *asked) {
    root_times *watch = context;
    reqtime_class was = reqtime_enter(&watch->times.book, REQTIME_OUTSIDE);
    https_outcome outcome = watch->exchanger.exchange(watch->exchanger.context, asked);
    reqtime_leave(&watch->times.book, was);
    return outcome;
}

root_exchanger root_times_exchanger(root_memory *memory, root_exchanger inner) {
    if (!memory->times.running) return inner;
    memory->times.exchanger = inner;
    return (root_exchanger){.context = &memory->times, .exchange = times_exchange};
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

static bool times_deliver(const evhost_outlet *outlet, const evhost_delivery *delivery) {
    root_memory *memory = outlet->context;
    const sock_kinds *kinds = &memory->wiring.sockets;
    uint64_t conn = 0;
    if (delivery->system == kinds->system && delivery->head.kind == kinds->received_kind) {
        core_str_t body = body_of(delivery, &conn);
        if (conn != 0) note_call(memory, conn, body);
    }
    return memory->times.outlet.deliver(&memory->times.outlet, delivery);
}

evhost_outlet root_times_outlet(root_memory *memory, evhost_outlet inner) {
    if (!memory->times.running) return inner;
    memory->times.outlet = inner;
    return (evhost_outlet){.context = memory, .deliver = times_deliver};
}

static uint32_t page_slot(const root_memory *memory, uint64_t ticket) {
    for (uint32_t index = 0; index < PAGESERVE_CONNECTIONS; index++) {
        if (memory->pages.server.slots[index].order == ticket) return index;
    }
    return PLIS_ROOM_CONN;
}

static void note_begun(root_memory *memory, uint64_t ticket) {
    reqtime_mark now = reqtime_look(&memory->times.times.book);
    reqtime_begun(memory->times.pages, page_slot(memory, ticket), &now);
}

static void note_page(root_memory *memory) {
    root_times *watch = &memory->times;
    core_str_t name = watch->asks.page_name(watch->asks.context);
    reqtime_named(watch->pages, page_slot(memory, watch->tickets[watch->place]), name);
}

static pageserve_person times_person(void *context, core_str_t email) {
    const root_memory *memory = context;
    return memory->times.asks.person(memory->times.asks.context, email);
}

static bool times_begin(void *context, const pageserve_ask *ask) {
    root_memory *memory = context;
    root_times *watch = &memory->times;
    note_begun(memory, ask->counter);
    watch->tickets[watch->place] = ask->counter;
    if (!watch->asks.begin(watch->asks.context, ask)) return false;
    note_page(memory);
    return true;
}

static pageserve_step times_step(void *context, core_buf_t *lines) {
    root_memory *memory = context;
    pageserve_step step = memory->times.asks.step(memory->times.asks.context, lines);
    note_page(memory);
    return step;
}

static void times_drop(void *context) {
    const root_memory *memory = context;
    memory->times.asks.drop(memory->times.asks.context);
}

static core_str_t times_page_name(void *context) {
    const root_memory *memory = context;
    return memory->times.asks.page_name(memory->times.asks.context);
}

static pageserve_read times_slowest_read(void *context) {
    const root_memory *memory = context;
    return memory->times.asks.slowest_read(memory->times.asks.context);
}

static void times_turn_to(void *context, uint32_t place) {
    root_memory *memory = context;
    memory->times.place = place < PAGESERVE_CONNECTIONS ? place : 0;
    memory->times.asks.turn_to(memory->times.asks.context, place);
}

pageserve_asks root_times_asks(root_memory *memory, pageserve_asks inner) {
    pageserve_asks asks = {.context = memory, .person = times_person, .begin = times_begin, .step = times_step, .drop = times_drop,
                           .page_name = times_page_name, .places = inner.places};
    if (!memory->times.running || inner.person == NULL || inner.begin == NULL || inner.step == NULL) return inner;
    if (inner.drop == NULL || inner.page_name == NULL) return inner;
    memory->times.asks = inner;
    if (inner.slowest_read != NULL) asks.slowest_read = times_slowest_read;
    if (inner.turn_to != NULL) asks.turn_to = times_turn_to;
    return asks;
}

static bool times_press_begin(void *context, const pageserve_press *press) {
    root_memory *memory = context;
    char room[TIMEROW_NAME_BYTES * 4];
    core_buf_t name;
    CORE_BUF_START(&name, room);
    note_begun(memory, press->handle.ticket);
    root_times_tap_name(table_of(memory), press->tap, &name);
    reqtime_named(memory->times.pages, page_slot(memory, press->handle.ticket), core_buf_str(&name));
    return memory->times.presses.begin(memory->times.presses.context, press);
}

static pageserve_step times_press_step(void *context, const pageserve_press_handle *handle, pageserve_press_answer *answer) {
    const root_memory *memory = context;
    return memory->times.presses.step(memory->times.presses.context, handle, answer);
}

static void times_press_drop(void *context, const pageserve_press_handle *handle) {
    const root_memory *memory = context;
    memory->times.presses.drop(memory->times.presses.context, handle);
}

pageserve_presses root_times_presses(root_memory *memory, pageserve_presses inner) {
    if (!memory->times.running || inner.begin == NULL || inner.step == NULL || inner.drop == NULL) return inner;
    memory->times.presses = inner;
    return (pageserve_presses){.context = memory, .begin = times_press_begin, .step = times_press_step, .drop = times_press_drop};
}
