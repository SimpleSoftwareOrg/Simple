#ifndef LIB_MOD_ADVICEBOOK_SRC_ADVICEBOOK_GLUE_H
#define LIB_MOD_ADVICEBOOK_SRC_ADVICEBOOK_GLUE_H

#include <stdint.h>

#include "lib/mod/advicebook/advicebook.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    ADVICEBOOK_SLOT_FOUND = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    ADVICEBOOK_SLOT_MADE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    ADVICEBOOK_SLOT_ANSWERED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    ADVICEBOOK_SLOT_GONE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3
};

__attribute__((warn_unused_result)) const advicebook_book *advicebook_read_book(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *advicebook_emit_made(ev_out *out, const advicebook_made *event, uint32_t tail_bytes);

void advicebook_on_found(const ev_view *view, const ev_head *head, const advicebook_found *event, ev_out *out);

#endif
