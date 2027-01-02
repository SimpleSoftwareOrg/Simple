#ifndef SYSTEMS_MONEY_MONEY_VIEW_COSTS_SRC_VIEW_COSTS_PART_H
#define SYSTEMS_MONEY_MONEY_VIEW_COSTS_SRC_VIEW_COSTS_PART_H

#include "systems/money/money/view_costs/view_costs_sheet.h"

enum { VIEW_COSTS_ROW_NIGHT = 1, VIEW_COSTS_ROW_LINE, VIEW_COSTS_ROW_BELOW, VIEW_COSTS_ROW_LOOSE,
       VIEW_COSTS_ROW_MORE, VIEW_COSTS_ROW_MORE_BELOW, VIEW_COSTS_ROW_GAP };

enum {
    VIEW_COSTS_KEY_ID = 1,
    VIEW_COSTS_KEY_DAY,
    VIEW_COSTS_KEY_FINAL,
    VIEW_COSTS_KEY_INCOME,
    VIEW_COSTS_KEY_GROSS,
    VIEW_COSTS_KEY_NET,
    VIEW_COSTS_KEY_BAR_VAT,
    VIEW_COSTS_KEY_DOOR_VAT,
    VIEW_COSTS_KEY_OTHER_VAT,
    VIEW_COSTS_KEY_BEYOND,
    VIEW_COSTS_KEY_NAME,
    VIEW_COSTS_KEY_CENTS,
    VIEW_COSTS_KEY_KNOWN,
    VIEW_COSTS_KEY_ESTIMATED,
    VIEW_COSTS_KEY_HOW,
    VIEW_COSTS_KEY_SOURCE,
    VIEW_COSTS_KEY_WHY,
    VIEW_COSTS_KEY_QUARTERS,
    VIEW_COSTS_KEY_LEFT_OUT,
    VIEW_COSTS_KEY_PAY_DIFFERS,
    VIEW_COSTS_KEY_PERSONS,
    VIEW_COSTS_KEY_UNKNOWN,
    VIEW_COSTS_KEY_GUESSED,
    VIEW_COSTS_KEY_COSTS,
    VIEW_COSTS_KEY_ONLY_TILL
};

void view_costs_choose(const costs_night *night, view_costs_choice *choice);
__attribute__((warn_unused_result)) bool view_costs_is_short(const view_costs_sheet_read *read, uint32_t index);
void view_costs_put_lines(rows *builder, const view_costs_sheet_read *read);
void view_costs_put_loose(rows *builder, const view_costs_sheet_read *read);

#endif
