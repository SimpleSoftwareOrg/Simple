#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_SYNC_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_SYNC_H

#include "systems/front/system/front_needs.h"

static const may_need front_needs_sync[] = {
    {.action = "sync.status", .kind = MAY_BASIC},
    {.action = "sync.run", .kind = MAY_BASIC, .writes = 1},
};

static const front_why front_whys_sync[] = {
    {.action = "sync.status", .why = "Whether the outside systems answer, no figures of the club."},
    {.action = "sync.run", .why = "Asks for the next regular look a little earlier and changes no record."},
};

#endif
