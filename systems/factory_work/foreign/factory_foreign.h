#ifndef SYSTEMS_FACTORY_WORK_FOREIGN_FACTORY_FOREIGN_H
#define SYSTEMS_FACTORY_WORK_FOREIGN_FACTORY_FOREIGN_H

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    FACTORY_FOREIGN_SCOPE = EV_SCOPE_FOREIGN,
    FACTORY_FOREIGN_CALL_REQUEST_1 = FACTORY_FOREIGN_SCOPE * EV_SCOPE_KINDS + 0,
    FACTORY_FOREIGN_ENDPOINTS_VERDICT = FACTORY_FOREIGN_SCOPE * EV_SCOPE_KINDS + 1
};

extern const ev_catalog factory_foreign;

#endif
