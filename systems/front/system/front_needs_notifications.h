#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_NOTIFICATIONS_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_NOTIFICATIONS_H

#include "systems/front/system/front_needs.h"

static const may_need front_needs_notifications[] = {
    {.action = "notifications.list", .kind = MAY_OWN},
    {.action = "notifications.mark_done", .kind = MAY_OWN, .writes = 1},
};

static const front_why front_whys_notifications[] = {
    {.action = "notifications.list", .why = "Each kind of notice belongs to an area, which the notices know."},
    {.action = "notifications.mark_done", .why = "Whoever may see a notice may close it, which the notices know."},
};

#endif
