#ifndef SYSTEMS_FRONT_SHARED_FRONT_WATCH_FRONT_NEEDS_WATCH_H
#define SYSTEMS_FRONT_SHARED_FRONT_WATCH_FRONT_NEEDS_WATCH_H

static const may_need front_needs_watch[] = {
    {.action = "system.now", .kind = MAY_OWNER},
    {.action = "system.requests", .kind = MAY_OWNER},
    {.action = "system.slowest", .kind = MAY_OWNER},
    {.action = "system.outside", .kind = MAY_OWNER},
    {.action = "system.room", .kind = MAY_OWNER},
    {.action = "system.tables", .kind = MAY_OWNER},
};

static const front_why front_whys_watch[] = {
    {.action = "system.now", .why = "Only owners look after the program itself."},
    {.action = "system.requests", .why = "It says what the team and Claude ask for, and how often."},
    {.action = "system.slowest", .why = "It says what the team and Claude ask for."},
    {.action = "system.outside", .why = "Only owners look after the services the club depends on."},
    {.action = "system.room", .why = "Only owners look after the program itself."},
    {.action = "system.tables", .why = "Only owners look after the program itself."},
};

#endif
