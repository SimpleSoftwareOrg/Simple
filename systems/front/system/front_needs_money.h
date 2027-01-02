#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_MONEY_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_MONEY_H

#include "systems/front/system/front_needs.h"
#include "systems/venue/people/catalog/people_areas.h"

static const may_need front_needs_money[] = {
    {.action = "money.get", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE}}},
    {.action = "money.list", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE}}},
    {.action = "money.set_forecast", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_CHANGE}}},
    {.action = "money.set_income", .kind = MAY_OWNER, .writes = 1},
    {.action = "money.add_cost_line", .kind = MAY_OWNER, .writes = 1},
    {.action = "money.rename_cost_line", .kind = MAY_OWNER, .writes = 1},
    {.action = "money.set_cost_position", .kind = MAY_OWNER, .writes = 1},
    {.action = "money.set_cost_rate", .kind = MAY_OWNER, .writes = 1},
    {.action = "money.set_usual_crew", .kind = MAY_OWNER, .writes = 1},
    {.action = "money.set_income_vat", .kind = MAY_OWNER, .writes = 1},
    {.action = "money.list_costs", .kind = MAY_OWNER},
    {.action = "money.set_salaried_person", .kind = MAY_OWNER, .writes = 1},
    {.action = "money.set_cost", .kind = MAY_OWNER, .writes = 1},
    {.action = "money.set_night_costs", .kind = MAY_OWNER, .writes = 1},
    {.action = "money.fill_costs", .kind = MAY_OWNER, .writes = 1},
    {.action = "money.answer_cost_gap", .kind = MAY_OWNER, .writes = 1},
    {.action = "money.night", .kind = MAY_OWNER},
    {.action = "money.night_bar", .kind = MAY_OWNER},
    {.action = "money.night_door", .kind = MAY_OWNER},
    {.action = "money.night_costs", .kind = MAY_OWNER},
    {.action = "money.night_tips", .kind = MAY_OWNER},
    {.action = "money.month", .kind = MAY_OWNER},
    {.action = "money.month_gaps", .kind = MAY_OWNER},
    {.action = "money.month_table", .kind = MAY_OWNER},
    {.action = "money.month_table_head", .kind = MAY_OWNER},
    {.action = "money.month_table_bills", .kind = MAY_OWNER},
};

static const front_why front_whys_money[] = {
    {.action = "money.get", .why = "Shows the takings of a night."},
    {.action = "money.list", .why = "Shows the takings of many nights."},
    {.action = "money.set_forecast", .why = "Changes the figure a night is compared with."},
    {.action = "money.set_income", .why = "Changes what a past night has earned."},
    {.action = "money.add_cost_line", .why = "Adds a kind of cost."},
    {.action = "money.rename_cost_line", .why = "Renames a kind of cost."},
    {.action = "money.set_cost_position", .why = "Changes who is counted in a cost."},
    {.action = "money.set_cost_rate", .why = "Changes what a cost comes to."},
    {.action = "money.set_usual_crew", .why = "Changes what a night is expected to take."},
    {.action = "money.set_income_vat", .why = "Changes what of the income is VAT."},
    {.action = "money.list_costs", .why = "Shows rates of pay and other costs."},
    {.action = "money.set_salaried_person", .why = "Changes what the shifts of a person cost."},
    {.action = "money.set_cost", .why = "Changes what a night has cost."},
    {.action = "money.set_night_costs", .why = "Changes several costs of one night at once."},
    {.action = "money.fill_costs", .why = "Fills missing costs of one month."},
    {.action = "money.answer_cost_gap", .why = "Answers one missing cost gap of a month."},
    {.action = "money.night", .why = "What came in on one night, and the tips."},
    {.action = "money.night_bar", .why = "What the bar sold on one night."},
    {.action = "money.night_door", .why = "The tickets of one night."},
    {.action = "money.night_costs", .why = "What one night cost and what is left."},
    {.action = "money.night_tips", .why = "The tips of one night."},
    {.action = "money.month", .why = "What one month took and what stays."},
    {.action = "money.month_gaps", .why = "What is missing in the costs of one month."},
    {.action = "money.month_table", .why = "The nights of one month's costs table."},
    {.action = "money.month_table_head", .why = "The columns of one month's costs table."},
    {.action = "money.month_table_bills", .why = "The monthly bills of one month's costs table."},
};

#endif
