#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_BANK_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_NEEDS_BANK_H

#include "systems/front/system/front_needs.h"
#include "systems/venue/people/catalog/people_areas.h"

static const may_need front_needs_bank[] = {
    {.action = "bank.card_income", .kind = MAY_AREA, .rule = MAY_ANY,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE},
              {.area = PEOPLE_AREA_BANK, .level = MAY_SEE}}},
    {.action = "bank.card_check", .kind = MAY_AREA, .rule = MAY_ANY,
     .term = {{.area = PEOPLE_AREA_NIGHT, .level = MAY_SEE},
              {.area = PEOPLE_AREA_BANK, .level = MAY_SEE}}},
    {.action = "bank.wallet", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_SEE}}},
    {.action = "bank.request_payment", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_CHANGE}}},
    {.action = "bank.list_requests", .kind = MAY_AREA, .rule = MAY_ALL,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_SEE}}},
    {.action = "bank.mark_paid", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_CHANGE}}},
    {.action = "bank.cancel_request", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1,
     .term = {{.area = PEOPLE_AREA_BANK, .level = MAY_CHANGE}}},
};

static const front_why front_whys_bank[] = {
    {.action = "bank.card_income", .why = "Card money of a night, needed at the night and at the books."},
    {.action = "bank.card_check", .why = "Card payments missing in the till for one night."},
    {.action = "bank.wallet", .why = "Shows balances and account numbers."},
    {.action = "bank.request_payment", .why = "Asks for money to be sent."},
    {.action = "bank.list_requests", .why = "Shows account numbers and amounts to pay."},
    {.action = "bank.mark_paid", .why = "Says that money was sent."},
    {.action = "bank.cancel_request", .why = "Takes back a wish to pay."},
};

#endif
