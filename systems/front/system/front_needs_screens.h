#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_SCREENS_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_SCREENS_H

#include "systems/front/system/front_needs.h"

static const may_need front_needs_screens[] = {
    {.action = "screens.list", .kind = MAY_OWNER},
    {.action = "screens.show", .kind = MAY_OWNER},
    {.action = "screens.guide", .kind = MAY_OWNER},
    {.action = "screens.try", .kind = MAY_OWNER, .writes = 1},
    {.action = "screens.keep", .kind = MAY_OWNER, .writes = 1},
    {.action = "screens.undo", .kind = MAY_OWNER, .writes = 1},
    {.action = "screens.history", .kind = MAY_OWNER},
    {.action = "screens.drop", .kind = MAY_OWNER, .writes = 1},
};

static const front_why front_whys_screens[] = {
    {.action = "screens.list", .why = "Only owners see tries that wait."},
    {.action = "screens.show", .why = "Only owners change the screens, so only they need their documents."},
    {.action = "screens.guide", .why = "Only owners change the screens, so only they need the guide."},
    {.action = "screens.try", .why = "Only owners change what the team sees."},
    {.action = "screens.keep", .why = "It changes the screen for everybody at once."},
    {.action = "screens.undo", .why = "It changes the screen for everybody at once."},
    {.action = "screens.history", .why = "It says who changed the screens and why."},
    {.action = "screens.drop", .why = "Only owners change what the team sees."},
};

#endif
