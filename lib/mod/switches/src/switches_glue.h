#ifndef LIB_MOD_SWITCHES_SRC_SWITCHES_GLUE_H
#define LIB_MOD_SWITCHES_SRC_SWITCHES_GLUE_H

#include <stdint.h>

#include "lib/mod/switches/switches.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    SWITCHES_SLOT_DECLARED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    SWITCHES_SLOT_SET = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1
};

__attribute__((warn_unused_result)) const switches_table *switches_read_table(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *switches_emit_declared(ev_out *out, const switches_declared *event, uint32_t tail_bytes);

void switches_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

#endif
