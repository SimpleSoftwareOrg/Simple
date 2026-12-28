#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_ACTIONS_COSTS_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_ACTIONS_COSTS_H

    {.family = "money", .name = "add_cost_line", .tool = "add_cost_line",
     .summary = "Add a kind of cost, such as rent or a DJ."},
    {.family = "money", .name = "rename_cost_line", .tool = "rename_cost_line",
     .summary = "Give a cost line another name."},
    {.family = "money", .name = "set_cost_position", .tool = "set_cost_position",
     .summary = "Say which shift position counts for a cost line."},
    {.family = "money", .name = "set_cost_rate", .tool = "set_cost_rate",
     .summary = "Set what a cost line costs from a day on."},
    {.family = "money", .name = "set_usual_crew", .tool = "set_usual_crew",
     .summary = "Set how many people or hours a kind of night usually takes."},
    {.family = "money", .name = "set_income_vat", .tool = "set_income_vat",
     .summary = "Set the VAT contained in the income."},
    {.family = "money", .name = "list_costs", .tool = "list_costs",
     .summary = "The cost lines with their rates, usual crews and the VAT of the income."},
    {.family = "money", .name = "set_salaried_person",
     .summary = "Say who is on a monthly pay from a day on (owners).", .tool = "set_salaried_person"},
    {.family = "money", .name = "set_cost", .tool = "set_cost",
     .summary = "Enter or correct what a cost line cost on a night or month (owners)."},

#endif
