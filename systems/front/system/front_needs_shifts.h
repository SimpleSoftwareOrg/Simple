#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_SHIFTS_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_SHIFTS_H

#include "systems/front/system/front_needs.h"
#include "systems/venue/people/catalog/people_areas.h"

static const may_need front_needs_shifts[] = {
    {.action = "shifts.list", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_ROSTER, .level = MAY_SEE}}},
    {.action = "shifts.mine", .kind = MAY_BASIC},
    {.action = "shifts.assign", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_ROSTER, .level = MAY_CHANGE}}},
    {.action = "shifts.unassign", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_ROSTER, .level = MAY_CHANGE}}},
    {.action = "shifts.add", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_ROSTER, .level = MAY_CHANGE}}},
    {.action = "shifts.remove", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_ROSTER, .level = MAY_CHANGE}}},
    {.action = "shifts.list_defaults", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_ROSTER, .level = MAY_SEE}}},
    {.action = "shifts.set_defaults", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_ROSTER, .level = MAY_CHANGE},
              {.area = PEOPLE_AREA_PAY, .level = MAY_CHANGE}}},
    {.action = "shifts.list_positions", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_ROSTER, .level = MAY_SEE}}},
    {.action = "shifts.set_position", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_ROSTER, .level = MAY_CHANGE},
              {.area = PEOPLE_AREA_PAY, .level = MAY_CHANGE}}},
};

static const front_why front_whys_shifts[] = {
    {.action = "shifts.list", .why = "Shows who works when; the pay fields have a need of their own."},
    {.action = "shifts.mine", .why = "Everybody sees their own shifts."},
    {.action = "shifts.assign", .why = "Decides who works."},
    {.action = "shifts.unassign", .why = "Decides who works."},
    {.action = "shifts.add", .why = "Adds a place to a night."},
    {.action = "shifts.remove", .why = "Takes a place out of a night."},
    {.action = "shifts.list_defaults", .why = "Shows how many people a series plans; the pay fields have a need of their own."},
    {.action = "shifts.set_defaults", .why = "The usual places of a series bring their usual pay with them."},
    {.action = "shifts.list_positions", .why = "Shows the positions; the pay fields have a need of their own."},
    {.action = "shifts.set_position", .why = "Sets the usual pay of a position."},
};

#endif
