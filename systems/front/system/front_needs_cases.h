#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_CASES_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_CASES_H

#include "systems/front/system/front_needs.h"

static const may_need front_needs_cases[] = {
    {.action = "cases.open", .kind = MAY_OWN, .writes = 1},
    {.action = "cases.get", .kind = MAY_OWN},
    {.action = "cases.list", .kind = MAY_OWN},
    {.action = "cases.grant", .kind = MAY_OWN, .writes = 1},
    {.action = "cases.revoke", .kind = MAY_OWN, .writes = 1},
    {.action = "cases.status", .kind = MAY_OWN},
    {.action = "cases.set_person", .kind = MAY_OWN, .writes = 1},
    {.action = "cases.person", .kind = MAY_OWN},
    {.action = "cases.people", .kind = MAY_OWN},
    {.action = "cases.role", .kind = MAY_OWN, .writes = 1},
    {.action = "cases.relate", .kind = MAY_OWN, .writes = 1},
    {.action = "cases.entry", .kind = MAY_OWN, .writes = 1},
    {.action = "cases.entries", .kind = MAY_OWN},
    {.action = "cases.action", .kind = MAY_OWN, .writes = 1},
    {.action = "cases.done", .kind = MAY_OWN, .writes = 1},
    {.action = "cases.outcome", .kind = MAY_OWN, .writes = 1},
    {.action = "cases.bans", .kind = MAY_OWN},
    {.action = "cases.audit", .kind = MAY_OWN},
    {.action = "cases.erase", .kind = MAY_OWN, .writes = 1},
};

static const front_why front_whys_cases[] = {
    {.action = "cases.open", .why = "The case files know who may open one."},
    {.action = "cases.get", .why = "Each case knows who may see it."},
    {.action = "cases.list", .why = "Each case knows who may see it."},
    {.action = "cases.grant", .why = "The case files know who may let others in."},
    {.action = "cases.revoke", .why = "The case files know who may let others in."},
    {.action = "cases.status", .why = "The case files answer each person for their own cases."},
    {.action = "cases.set_person", .why = "The case files know who may write a profile."},
    {.action = "cases.person", .why = "Each case knows who may see it."},
    {.action = "cases.people", .why = "Each case knows who may see it."},
    {.action = "cases.role", .why = "The case files know who may write."},
    {.action = "cases.relate", .why = "The case files know who may write."},
    {.action = "cases.entry", .why = "Each case knows who may add to it."},
    {.action = "cases.entries", .why = "Each case knows who may see it."},
    {.action = "cases.action", .why = "Each case knows who may add to it."},
    {.action = "cases.done", .why = "Each case knows who may add to it."},
    {.action = "cases.outcome", .why = "The case files know who may decide."},
    {.action = "cases.bans", .why = "The case files know who stands at the door."},
    {.action = "cases.audit", .why = "The case files know who may see who looked."},
    {.action = "cases.erase", .why = "The case files know who may erase."},
};

#endif
