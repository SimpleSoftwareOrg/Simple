#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_CALENDAR_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_CALENDAR_H

#include "systems/front/system/front_needs.h"

static const may_need front_needs_calendar[] = {
    {.action = "calendar.upcoming", .kind = MAY_BASIC},
    {.action = "calendar.find", .kind = MAY_BASIC},
    {.action = "calendar.series", .kind = MAY_BASIC},
    {.action = "calendar.content", .kind = MAY_BASIC},
    {.action = "calendar.night", .kind = MAY_BASIC},
    {.action = "calendar.line_up_due", .kind = MAY_OWNER},
};

static const front_why front_whys_calendar[] = {
    {.action = "calendar.upcoming", .why = "The coming nights are public to the whole team."},
    {.action = "calendar.find", .why = "Dates, names and states of events, which the whole team works by."},
    {.action = "calendar.series", .why = "Names of the recurring events, no figures."},
    {.action = "calendar.content", .why = "What guests are told about an event, no figures."},
    {.action = "calendar.night", .why = "The events of one night, which the whole team works by."},
    {.action = "calendar.line_up_due", .why = "Coming nights without a line-up, for owners only."},
};

#endif
