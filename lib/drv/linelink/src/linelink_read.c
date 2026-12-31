#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/linelink/src/linelink_internal.h"

typedef enum { STEP_ON = 0, STEP_MORE, STEP_STOP } step_rc;

static bool seat_free(linelink *link, linelink_slot *slot, uint32_t connection) {
    for (uint32_t index = 0; index < LINELINK_SLOTS; index++) {
        linelink_slot *holder = &link->slots[index];
        if (holder->connection != connection) continue;
        linelink_doom(holder->order > slot->order ? slot : holder, LINE_CLOSED_REPLACED);
        return false;
    }
    return true;
}

static void believe(linelink_slot *slot, linelink_place *place, const linebook_place *book, uint64_t heard) {
    slot->next = heard + 1u;
    if (heard > book->went) {
        linelink_doom(slot, LINE_CLOSED_COUNT);
        return;
    }
    place->heard = heard;
    if (place->told > heard) place->told = heard;
}

static step_rc hear_greeting(linelink *link, linelink_slot *slot, const linewire_message *message) {
    const linebook_place *book = &link->book->places[message->connection - 1u];
    linelink_place *place = &link->places[message->connection - 1u];
    const line_opened opened = {.heard = message->number, .connection = message->connection};
    if (slot->connection != 0) {
        linelink_doom(slot, LINE_CLOSED_NOT_UNDERSTOOD);
        return STEP_STOP;
    }
    if (!seat_free(link, slot, message->connection)) return STEP_STOP;
    if (place->asked > book->came || linelink_opening(link, message->connection)) return STEP_STOP;
    slot->connection = message->connection;
    slot->greets = true;
    believe(slot, place, book, message->number);
    place->opened = book->opened + 1u;
    linelink_push(link, link->config.kinds.opened, &opened, sizeof opened);
    return STEP_ON;
}

static step_rc hear_say(linelink *link, linelink_slot *slot, const linewire_message *message) {
    uint64_t came = link->book->places[slot->connection - 1u].came;
    linelink_place *place = &link->places[slot->connection - 1u];
    const line_text head = {.number = message->number, .connection = slot->connection, .length = message->length};
    if (place->asked > came) return STEP_STOP;
    if (message->number <= came) {
        slot->repeats = true;
        return STEP_ON;
    }
    if (message->number != came + 1u) {
        linelink_doom(slot, LINE_CLOSED_COUNT);
        return STEP_STOP;
    }
    if (message->length > 0) memcpy(link->event + sizeof head, message->text, message->length);
    place->asked = message->number;
    linelink_push(link, link->config.kinds.came, &head, LINE_TEXT_BYTES + message->length);
    return STEP_ON;
}

static step_rc hear_taken(linelink *link, linelink_slot *slot, uint64_t number) {
    linelink_place *place = &link->places[slot->connection - 1u];
    if (number >= slot->next) {
        linelink_doom(slot, LINE_CLOSED_COUNT);
        return STEP_STOP;
    }
    if (number > place->heard) place->heard = number;
    return STEP_ON;
}

static step_rc hear(linelink *link, linelink_slot *slot, const linewire_message *message) {
    if (message->verb == LINEWIRE_GREETING) return hear_greeting(link, slot, message);
    if (slot->connection == 0) {
        linelink_doom(slot, LINE_CLOSED_NOT_UNDERSTOOD);
        return STEP_STOP;
    }
    if (message->verb == LINEWIRE_SAY) return hear_say(link, slot, message);
    return hear_taken(link, slot, message->number);
}

static step_rc one_message(linelink *link, linelink_slot *slot) {
    linewire_message message;
    uint32_t used = 0;
    linewire_rc said;
    step_rc step;
    if (!linelink_can_push(link) || slot->doom != 0) return STEP_STOP;
    said = linewire_read(slot->read + slot->read_off, slot->read_len - slot->read_off, &message, &used);
    if (said == LINEWIRE_MORE) return STEP_MORE;
    if (said != LINEWIRE_OK) {
        linelink_doom(slot, said == LINEWIRE_TOO_LONG ? LINE_CLOSED_TOO_LONG : LINE_CLOSED_NOT_UNDERSTOOD);
        return STEP_STOP;
    }
    step = hear(link, slot, &message);
    if (step == STEP_ON) slot->read_off += used;
    return step;
}

static step_rc messages(linelink *link, linelink_slot *slot) {
    step_rc step = STEP_ON;
    while (step == STEP_ON) step = one_message(link, slot);
    return step;
}

static bool receive(linelink *link, uint32_t index) {
    linelink_slot *slot = &link->slots[index];
    size_t got = 0;
    punix_rc_t said;
    memmove(slot->read, slot->read + slot->read_off, slot->read_len - slot->read_off);
    slot->read_len -= slot->read_off;
    slot->read_off = 0;
    said = punix_recv(&link->listener, index, (punix_buf_t){slot->read + slot->read_len, LINEWIRE_MOST - slot->read_len}, &got);
    if (said == PUNIX_AGAIN) return false;
    uint32_t more = 0;
    if (said != PUNIX_OK || got == 0 || got > LINEWIRE_MOST - slot->read_len || !core_narrow_u32(got, &more)) {
        linelink_doom(slot, LINE_CLOSED_GONE);
        return false;
    }
    slot->read_len += more;
    return true;
}

void linelink_read(linelink *link, uint32_t index) {
    linelink_slot *slot = &link->slots[index];
    step_rc step = messages(link, slot);
    uint32_t round = 0;
    while (step == STEP_MORE && round < LINELINK_RECVS && receive(link, index)) {
        step = messages(link, slot);
        round++;
    }
    if (round == LINELINK_RECVS) link->more = true;
}
