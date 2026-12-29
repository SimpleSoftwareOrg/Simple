#ifndef LIB_MOD_CONSENTBOOK_SRC_CONSENTBOOK_GLUE_H
#define LIB_MOD_CONSENTBOOK_SRC_CONSENTBOOK_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/consentbook/consentbook.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    CONSENTBOOK_SLOT_WANTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    CONSENTBOOK_SLOT_ANSWERED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    CONSENTBOOK_SLOT_REFUSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    CONSENTBOOK_SLOT_SWITCHED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    CONSENTBOOK_SLOT_FORGOTTEN = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4
};

__attribute__((warn_unused_result)) const consentbook_settings *consentbook_read_settings(const ev_view *view);
__attribute__((warn_unused_result)) const consentbook_book *consentbook_read_book(const ev_view *view);
__attribute__((warn_unused_result)) bool consentbook_emit_answered(ev_out *out, const consentbook_answered *event);
__attribute__((warn_unused_result)) bool consentbook_emit_refused(ev_out *out, const consentbook_refused *event);
__attribute__((warn_unused_result)) bool consentbook_emit_switched(ev_out *out, const consentbook_switched *event);

void consentbook_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);
void consentbook_on_wanted(const ev_view *view, const ev_head *head, const consentbook_wanted *event, ev_out *out);

#endif
