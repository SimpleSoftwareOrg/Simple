#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/linelink/src/linelink_internal.h"

static linewire_message next_line(const linelink *link, linelink_slot *slot) {
    const linebook_row *row = linebook_row_of(&link->book->places[slot->connection - 1u], slot->next);
    linewire_message message = {.verb = LINEWIRE_SAY, .number = slot->next, .length = row->length, .text = row->text};
    slot->next++;
    return message;
}

static bool has_line(const linelink *link, linelink_slot *slot) {
    const linebook_place *place = &link->book->places[slot->connection - 1u];
    if (linelink_opening(link, slot->connection)) return false;
    if (slot->next <= place->taken) slot->next = place->taken + 1u;
    return slot->next <= place->went;
}

static bool compose(const linelink *link, linelink_slot *slot) {
    const linebook_place *place = &link->book->places[slot->connection - 1u];
    linewire_message message;
    if (slot->greets || slot->repeats || place->came > slot->said) {
        message = (linewire_message){.verb = slot->greets ? LINEWIRE_GREETING : LINEWIRE_TAKEN,
                                     .connection = slot->connection, .number = place->came};
        slot->greets = false;
        slot->repeats = false;
        slot->said = place->came;
    } else if (has_line(link, slot)) {
        message = next_line(link, slot);
    } else {
        return false;
    }
    slot->send_off = 0;
    slot->send_len = linewire_write(slot->send, &message);
    slot->moved_ms = link->now_ms;
    return true;
}

static bool send_some(linelink *link, uint32_t index) {
    linelink_slot *slot = &link->slots[index];
    size_t put = 0;
    punix_cbuf_t rest = {.ptr = slot->send + slot->send_off, .len = slot->send_len - slot->send_off};
    punix_rc_t said = punix_send(&link->listener, index, rest, &put);
    if (said == PUNIX_AGAIN) return false;
    uint32_t moved = 0;
    if (said != PUNIX_OK || put > rest.len || !core_narrow_u32(put, &moved)) {
        linelink_doom(slot, LINE_CLOSED_GONE);
        return false;
    }
    slot->send_off += moved;
    slot->moved_ms = link->now_ms;
    return true;
}

void linelink_send(linelink *link, uint32_t index) {
    linelink_slot *slot = &link->slots[index];
    if (slot->connection == 0) return;
    for (uint32_t round = 0; round < LINELINK_SENDS; round++) {
        if (slot->send_off == slot->send_len && !compose(link, slot)) return;
        if (!send_some(link, index)) return;
    }
    link->more = true;
}
