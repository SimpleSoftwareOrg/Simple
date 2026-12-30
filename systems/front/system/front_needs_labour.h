#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_LABOUR_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_LABOUR_H

#include "systems/front/system/front_needs.h"
#include "systems/venue/people/catalog/people_areas.h"

static const may_need front_needs_labour[] = {
    {.action = "labour.contracts", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_PAY, .level = MAY_SEE}}},
    {.action = "labour.set_contract", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_PAY, .level = MAY_CHANGE}}},
    {.action = "labour.set_role", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_PAY, .level = MAY_CHANGE}}},
    {.action = "labour.report", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_PAY, .level = MAY_SEE}}},
    {.action = "labour.coverage", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_PAY, .level = MAY_SEE},
              {.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE}}},
    {.action = "labour.approve_schedule", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_PAY, .level = MAY_CHANGE}}},
    {.action = "labour.export", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_PAY, .level = MAY_SEE}}},
};

static const front_why front_whys_labour[] = {
    {.action = "labour.contracts", .why = "Shows the contracts of people."},
    {.action = "labour.set_contract", .why = "Writes a contract of a person."},
    {.action = "labour.set_role", .why = "Changes how the hours of a position are judged."},
    {.action = "labour.report", .why = "Shows hours and contracts person by person."},
    {.action = "labour.coverage", .why = "Shows staff against the takings of each hour."},
    {.action = "labour.approve_schedule", .why = "Fixes the plan the working hours are judged by."},
    {.action = "labour.export", .why = "Gives out the hours of people with a contract."},
};

#endif
