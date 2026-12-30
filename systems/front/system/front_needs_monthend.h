#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_MONTHEND_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_MONTHEND_H

#include "systems/front/system/front_needs.h"
#include "systems/venue/people/catalog/people_areas.h"

static const may_need front_needs_monthend[] = {
    {.action = "monthend.status", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_SEE},
              {.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE},
              {.area = PEOPLE_AREA_PAY, .level = MAY_SEE}}},
    {.action = "monthend.confirm", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_CHANGE},
              {.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE},
              {.area = PEOPLE_AREA_PAY, .level = MAY_SEE}}},
    {.action = "monthend.devices", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_SEE}}},
    {.action = "monthend.set_device", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_CHANGE}}},
    {.action = "monthend.submit_fiscal_report", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_CHANGE}}},
    {.action = "monthend.fiscal", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_SEE}}},
    {.action = "monthend.set_supplier_class", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_CHANGE}}},
    {.action = "monthend.pnl", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_SEE},
              {.area = PEOPLE_AREA_PAY, .level = MAY_SEE}}},
    {.action = "monthend.export", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_SEE},
              {.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE},
              {.area = PEOPLE_AREA_PAY, .level = MAY_SEE}}},
    {.action = "monthend.close", .kind = MAY_OWNER, .writes = 1,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_CHANGE}}},
    {.action = "monthend.reopen", .kind = MAY_OWNER, .writes = 1,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_CHANGE}}},
};

static const front_why front_whys_monthend[] = {
    {.action = "monthend.status", .why = "Shows how the books of a month stand, with cash not explained and shift pay."},
    {.action = "monthend.confirm", .why = "Says that a step of the month is done and shows cash not explained."},
    {.action = "monthend.devices", .why = "Shows the registers and which reports are there."},
    {.action = "monthend.set_device", .why = "Changes the list of registers."},
    {.action = "monthend.submit_fiscal_report", .why = "Writes the figures of a register for the tax office."},
    {.action = "monthend.fiscal", .why = "Shows the figures of a month for each register."},
    {.action = "monthend.set_supplier_class", .why = "Moves costs to another line of the month, closed months too."},
    {.action = "monthend.pnl", .why = "Shows what a month earned and what it cost, pay too."},
    {.action = "monthend.export", .why = "Gives out bank lines and the cash book of a month, wages among them."},
    {.action = "monthend.close", .why = "Fixes the figures of a month."},
    {.action = "monthend.reopen", .why = "Opens figures again that were already given out."},
};

#endif
