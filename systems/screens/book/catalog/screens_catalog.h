#ifndef SYSTEMS_SCREENS_BOOK_CATALOG_SCREENS_CATALOG_H
#define SYSTEMS_SCREENS_BOOK_CATALOG_SCREENS_CATALOG_H

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/screenbook/catalog/screenbook_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"

enum {
    SCREENS_SCOPE = 1,
    SCREENS_TRIED = SCREENS_SCOPE * EV_SCOPE_KINDS + 0,
    SCREENS_KEPT = SCREENS_SCOPE * EV_SCOPE_KINDS + 1,
    SCREENS_DROPPED = SCREENS_SCOPE * EV_SCOPE_KINDS + 2,
    SCREENS_CLOCK_TICK = SCREENS_SCOPE * EV_SCOPE_KINDS + 3,
    SCREENS_CLOCK_WAKE = SCREENS_SCOPE * EV_SCOPE_KINDS + 4,
    SCREENS_CALL_ASKED = SCREENS_SCOPE * EV_SCOPE_KINDS + 5,
    SCREENS_CALL_REPLY = SCREENS_SCOPE * EV_SCOPE_KINDS + 6,
    SCREENS_DECLARE_ROW = SCREENS_SCOPE * EV_SCOPE_KINDS + 7
};

enum { SCREENS_ENTRIES = 8 };

enum {
    SCREENS_TOOL_LIST = 0,
    SCREENS_TOOL_SHOW = 1,
    SCREENS_TOOL_GUIDE = 2,
    SCREENS_TOOL_TRY = 3,
    SCREENS_TOOL_KEEP = 4,
    SCREENS_TOOL_UNDO = 5,
    SCREENS_TOOL_HISTORY = 6,
    SCREENS_TOOL_DROP = 7,
    SCREENS_TOOLS = 8
};

extern const ev_catalog screens_catalog;
extern const declare_table screens_table;
extern const declare_tool screens_rows[SCREENS_TOOLS];

#endif
