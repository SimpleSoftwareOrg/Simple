#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_ACTIONS_COSTS_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_ACTIONS_COSTS_H

    {.family = "money", .name = "add_cost_line", .tool = "add_cost_line",
     .summary = "New kind of cost (DJ)."},
    {.family = "money", .name = "rename_cost_line", .tool = "rename_cost_line",
     .summary = "Rename a line."},
    {.family = "money", .name = "set_cost_position", .tool = "set_cost_position",
     .summary = "A line's shift position."},
    {.family = "money", .name = "set_cost_rate", .tool = "set_cost_rate",
     .summary = "A line's cost from a day."},
    {.family = "money", .name = "set_usual_crew", .tool = "set_usual_crew",
     .summary = "Usual people or hours of a night."},
    {.family = "money", .name = "set_income_vat", .tool = "set_income_vat",
     .summary = "VAT inside income."},
    {.family = "money", .name = "list_costs", .tool = "list_costs",
     .summary = "Lines, rates, crews, VAT."},
    {.family = "money", .name = "set_salaried_person",
     .summary = "Monthly pay, who (owners).", .tool = "set_salaried_person"},
    {.family = "money", .name = "set_cost", .tool = "set_cost",
     .summary = "What a cost was, by night or month (owners)."},

#endif
