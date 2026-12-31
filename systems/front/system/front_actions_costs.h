#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_ACTIONS_COSTS_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_ACTIONS_COSTS_H

    {.family = "money", .name = "add_cost_line", .tool = "add_cost_line",
     .summary = "New kind of cost."},
    {.family = "money", .name = "rename_cost_line", .tool = "rename_cost_line",
     .summary = "Rename a line."},
    {.family = "money", .name = "set_cost_position", .tool = "set_cost_position",
     .summary = "Its shift position."},
    {.family = "money", .name = "set_cost_rate", .tool = "set_cost_rate",
     .summary = "Its cost from a day."},
    {.family = "money", .name = "set_usual_crew", .tool = "set_usual_crew",
     .summary = "Usual crew of a night."},
    {.family = "money", .name = "set_income_vat", .tool = "set_income_vat",
     .summary = "VAT inside income."},
    {.family = "money", .name = "list_costs", .tool = "list_costs",
     .summary = "Lines, rates, crews, VAT."},
    {.family = "money", .name = "set_salaried_person",
     .summary = "Monthly pay, who (owners).", .tool = "set_salaried_person"},
    {.family = "money", .name = "set_cost", .tool = "set_cost",
     .summary = "Cost of a night or month (owners)."},

#endif
