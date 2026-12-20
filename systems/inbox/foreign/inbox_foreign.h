#ifndef SYSTEMS_INBOX_FOREIGN_INBOX_FOREIGN_H
#define SYSTEMS_INBOX_FOREIGN_INBOX_FOREIGN_H

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    INBOX_FOREIGN_SCOPE = EV_SCOPE_FOREIGN,
    INBOX_FOREIGN_CALL_REQUEST_8 = INBOX_FOREIGN_SCOPE * EV_SCOPE_KINDS + 0,
    INBOX_FOREIGN_ENDPOINTS_VERDICT = INBOX_FOREIGN_SCOPE * EV_SCOPE_KINDS + 1
};

enum { INBOX_FOREIGN_COUNT = 2 };

extern const ev_catalog inbox_foreign;

#endif
