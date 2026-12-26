#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/buslink/src/buslink_glue.h"

static void refuse(const buslink_arrived *event, uint8_t reason, ev_out *out) {
    const buslink_refused refused = {.list = event->list, .system = event->system, .kind = event->kind, .seq = event->seq,
                                     .writer = event->writer, .bytes = event->bytes, .reason = reason};
    (void)buslink_emit_refused(out, &refused);
}

static void tell_the_hole(const buslink_ways *state, const buslink_arrived *event, ev_out *out) {
    const buslink_way *way = buslink_way_of(state, event->list, event->system);
    const buslink_hole hole = {.list = event->list, .system = event->system, .last = way == NULL ? 0 : way->last,
                               .before = event->before, .seq = event->seq};
    if (way == NULL || way->hole_told == 0) (void)buslink_emit_hole(out, &hole);
}

static uint16_t slot_of(const ev_view *view, uint16_t kind) {
    uint16_t slot = BUSLINK_FIRST_SLOT;
    while (slot < BUSLINK_FIRST_SLOT + BUSLINK_SLOTS && ev_view_kind(view, slot) != kind) slot++;
    return slot;
}

static void give_on(const ev_view *view, const buslink_arrived *event, uint16_t into, ev_out *out) {
    uint32_t bytes = 0;
    const unsigned char *stored = ev_view_tail(view, &bytes);
    uint16_t slot = slot_of(view, into);
    unsigned char *payload = NULL;
    if (slot == BUSLINK_FIRST_SLOT + BUSLINK_SLOTS) {
        refuse(event, BUSLINK_REFUSED_NO_SLOT, out);
        return;
    }
    payload = buslink_emit_slot(out, view, slot, bytes);
    if (payload == NULL) return;
    if (bytes > 0) memcpy(payload, stored, bytes);
    ev_commit(out);
}

static uint8_t reason_of(buslink_answer answer) {
    if (answer == BUSLINK_NO_ROW) return BUSLINK_REFUSED_NO_ROW;
    return answer == BUSLINK_WRONG_LENGTH ? BUSLINK_REFUSED_LENGTH : BUSLINK_REFUSED_NO_PLACE;
}

void buslink_on_arrived(const ev_view *view, const ev_head *head, const buslink_arrived *event, ev_out *out) {
    const buslink_ways *state = buslink_read_ways(view);
    const buslink_answer answer = state == NULL ? BUSLINK_OLD : buslink_judge(state, event);
    (void)head;
    if (answer == BUSLINK_OLD) return;
    if (answer == BUSLINK_HOLE) {
        tell_the_hole(state, event, out);
    } else if (answer == BUSLINK_GIVEN_ON) {
        give_on(view, event, buslink_row_of(state, event)->into, out);
    } else {
        refuse(event, reason_of(answer), out);
    }
}
