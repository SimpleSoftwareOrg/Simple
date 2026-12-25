#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_PEOPLE_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_PEOPLE_H

#include "systems/front/system/front_needs.h"

static const may_need front_needs_people[] = {
    {.action = "people.list", .kind = MAY_BASIC},
    {.action = "people.add", .kind = MAY_OWNER, .writes = 1},
    {.action = "people.update", .kind = MAY_OWNER, .writes = 1},
    {.action = "people.remove", .kind = MAY_OWNER, .writes = 1},
};

static const front_why front_whys_people[] = {
    {.action = "people.list", .why = "Who belongs to the team; the columns have needs of their own."},
    {.action = "people.add", .why = "Decides who belongs to the team."},
    {.action = "people.update", .why = "An address decides who somebody is at sign-in."},
    {.action = "people.remove", .why = "Decides who no longer belongs to the team."},
};

#endif
