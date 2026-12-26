#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_RESERVATIONS_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_RESERVATIONS_H

#include "systems/front/system/front_needs.h"
#include "systems/venue/people/catalog/people_areas.h"

static const may_need front_needs_reservations[] = {
    {.action = "reservations.list", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_GUESTS, .level = MAY_SEE}}},
    {.action = "reservations.get", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_GUESTS, .level = MAY_SEE}}},
    {.action = "reservations.update", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_GUESTS, .level = MAY_CHANGE}}},
    {.action = "reservations.cancel", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_GUESTS, .level = MAY_CHANGE}}},
    {.action = "reservations.reinstate", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_GUESTS, .level = MAY_CHANGE}}},
    {.action = "reservations.book", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_GUESTS, .level = MAY_CHANGE}}},
};

static const front_why front_whys_reservations[] = {
    {.action = "reservations.list", .why = "Shows names of guests with table and time."},
    {.action = "reservations.get", .why = "Shows one guest's booking; the contact fields have a need of their own."},
    {.action = "reservations.update", .why = "Changes a guest's booking."},
    {.action = "reservations.cancel", .why = "Takes a guest's table away."},
    {.action = "reservations.reinstate", .why = "Gives a guest the table back."},
    {.action = "reservations.book", .why = "Books a table in a guest's name."},
};

#endif
