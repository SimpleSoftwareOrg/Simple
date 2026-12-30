#include <string.h>

#include "lib/drv/linelink/src/linelink_internal.h"

bool linelink_can_push(const linelink *link) {
    return evhost_is_open(link->config.host) && !drv_inlet_holding(&link->inlet);
}

bool linelink_opening(const linelink *link, uint32_t connection) {
    return link->places[connection - 1u].opened > link->book->places[connection - 1u].opened;
}

void linelink_push(linelink *link, uint16_t kind, const void *fixed, uint32_t len) {
    const evhost_input input = {.system = link->config.kinds.system, .kind = kind, .len = len, .payload = link->event};
    memcpy(link->event, fixed, len < LINE_TEXT_BYTES ? len : (uint32_t)LINE_TEXT_BYTES);
    (void)drv_inlet_push(&link->inlet, &input);
}

void linelink_doom(linelink_slot *slot, uint8_t reason) {
    if (slot->doom == 0) slot->doom = reason;
}

static bool stalled(const linelink *link, const linelink_slot *slot) {
    if (slot->connection != 0 && slot->send_off == slot->send_len) return false;
    return link->now_ms >= slot->moved_ms && link->now_ms - slot->moved_ms >= LINELINK_STALL_MS;
}

static void close_slot(linelink *link, uint32_t index) {
    linelink_slot *slot = &link->slots[index];
    const line_closed closed = {.connection = slot->connection, .reason = slot->doom};
    (void)punix_close_conn(&link->listener, index);
    memset(slot, 0, offsetof(linelink_slot, read));
    if (closed.connection != 0) linelink_push(link, link->config.kinds.closed, &closed, sizeof closed);
}

void linelink_judge(linelink *link, uint32_t index) {
    linelink_slot *slot = &link->slots[index];
    if (stalled(link, slot)) linelink_doom(slot, LINE_CLOSED_STALLED);
    if (slot->doom != 0 && linelink_can_push(link)) close_slot(link, index);
}

static bool refusal_is_due(const linebook_place *book, const linelink_place *place) {
    if (book->refused == 0 || place->told_fault == book->faults) return false;
    return book->refused != LINE_REFUSED_FULL || book->went - book->taken < LINE_WAITING_MOST;
}

static void tell_place(linelink *link, uint32_t connection) {
    const linebook_place *book = &link->book->places[connection - 1u];
    linelink_place *place = &link->places[connection - 1u];
    const line_refused refused = {.number = book->went + 1u, .connection = connection, .reason = book->refused};
    const line_taken taken = {.number = place->heard, .connection = connection};
    if (refusal_is_due(book, place) && linelink_can_push(link)) {
        place->told_fault = book->faults;
        linelink_push(link, link->config.kinds.refused, &refused, sizeof refused);
    }
    if (place->heard > place->told && linelink_can_push(link)) {
        place->told = place->heard;
        linelink_push(link, link->config.kinds.taken, &taken, sizeof taken);
    }
}

void linelink_tell(linelink *link) {
    for (uint32_t connection = 1; connection <= LINE_CONNECTIONS; connection++) tell_place(link, connection);
}

void linelink_accept(linelink *link) {
    uint32_t index = 0;
    if (punix_accept(&link->listener, &index) != PUNIX_OK) return;
    memset(&link->slots[index], 0, offsetof(linelink_slot, read));
    link->slots[index].moved_ms = link->now_ms;
    link->accepted++;
    link->slots[index].order = link->accepted;
    link->more = true;
}
