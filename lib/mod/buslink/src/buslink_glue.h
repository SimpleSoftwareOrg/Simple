#ifndef LIB_MOD_BUSLINK_SRC_BUSLINK_GLUE_H
#define LIB_MOD_BUSLINK_SRC_BUSLINK_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/buslink/buslink.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    BUSLINK_SLOT_ARRIVED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    BUSLINK_SLOT_HOLE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    BUSLINK_SLOT_REFUSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    BUSLINK_SLOT_INTO_1 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    BUSLINK_SLOT_INTO_2 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    BUSLINK_SLOT_INTO_3 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    BUSLINK_SLOT_INTO_4 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    BUSLINK_SLOT_INTO_5 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7,
    BUSLINK_SLOT_INTO_6 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 8,
    BUSLINK_SLOT_INTO_7 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 9,
    BUSLINK_SLOT_INTO_8 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 10,
    BUSLINK_SLOT_INTO_9 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 11,
    BUSLINK_SLOT_INTO_10 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 12,
    BUSLINK_SLOT_INTO_11 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 13,
    BUSLINK_SLOT_INTO_12 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 14,
    BUSLINK_SLOT_INTO_13 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 15,
    BUSLINK_SLOT_INTO_14 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 16,
    BUSLINK_SLOT_INTO_15 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 17,
    BUSLINK_SLOT_INTO_16 = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 18
};

__attribute__((warn_unused_result)) const buslink_ways *buslink_read_ways(const ev_view *view);
__attribute__((warn_unused_result)) bool buslink_emit_hole(ev_out *out, const buslink_hole *event);
__attribute__((warn_unused_result)) bool buslink_emit_refused(ev_out *out, const buslink_refused *event);
__attribute__((warn_unused_result)) unsigned char *buslink_emit_slot(ev_out *out, const ev_view *view, uint16_t slot, uint32_t bytes);

void buslink_on_arrived(const ev_view *view, const ev_head *head, const buslink_arrived *event, ev_out *out);

_Static_assert(BUSLINK_SLOT_INTO_1 == EV_SCOPE_SLOT * EV_SCOPE_KINDS + BUSLINK_FIRST_SLOT, "the open slots begin here");
_Static_assert(BUSLINK_SLOT_INTO_16 == BUSLINK_SLOT_INTO_1 + BUSLINK_SLOTS - 1, "there are 16 open slots");

#endif
