#ifndef LIB_MOD_SCREENBOOK_SRC_SCREENBOOK_GLUE_H
#define LIB_MOD_SCREENBOOK_SRC_SCREENBOOK_GLUE_H

#include "lib/mod/screenbook/screenbook.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    SCREENBOOK_SLOT_TRIED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    SCREENBOOK_SLOT_KEPT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    SCREENBOOK_SLOT_DROPPED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2
};

#endif
