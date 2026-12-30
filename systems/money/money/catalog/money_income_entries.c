#include "systems/money/money/catalog/money_catalog.h"

static const ev_field money_sales_put_night_income_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(money_sales_night_income, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(money_sales_night_income, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(money_sales_night_income, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(money_sales_night_income, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(money_sales_night_income, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(money_sales_night_income, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(money_sales_night_income, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(money_sales_night_income, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(money_sales_night_income, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "night", .scalar = EV_I32, .offset = offsetof(money_sales_night_income, night), .count = 1},
    {.name = "visitors", .scalar = EV_U32, .offset = offsetof(money_sales_night_income, visitors), .count = 1},
    {.name = "bar_cents", .scalar = EV_I64, .offset = offsetof(money_sales_night_income, bar_cents), .count = 1},
    {.name = "door_cents", .scalar = EV_I64, .offset = offsetof(money_sales_night_income, door_cents), .count = 1},
};

static const ev_field money_sales_night_visitors_set_fields[] = {
    {.name = "night", .scalar = EV_I32, .offset = offsetof(money_sales_night_visitors, night), .count = 1,
     .bounded = true, .low = MONEY_NIGHT_MIN, .high = MONEY_NIGHT_MAX},
    {.name = "visitors", .scalar = EV_U32, .offset = offsetof(money_sales_night_visitors, visitors), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_NIGHT_MAX_VISITORS},
};

static const ev_field money_answered_income_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(money_answered_income, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(money_answered_income, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(money_answered_income, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(money_answered_income, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(money_answered_income, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(money_answered_income, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(money_answered_income, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(money_answered_income, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(money_answered_income, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "before_bar_cents", .scalar = EV_I64, .offset = offsetof(money_answered_income, before_bar_cents), .count = 1},
    {.name = "before_door_cents", .scalar = EV_I64, .offset = offsetof(money_answered_income, before_door_cents), .count = 1},
    {.name = "night", .scalar = EV_I32, .offset = offsetof(money_answered_income, night), .count = 1},
    {.name = "before_visitors", .scalar = EV_U32, .offset = offsetof(money_answered_income, before_visitors), .count = 1},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(money_answered_income, outcome), .count = 1,
     .bounded = true, .low = MONEY_OUTCOME_CHANGED, .high = MONEY_OUTCOME_REFUSED},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(money_answered_income, reason), .count = 1},
    {.name = "before_source", .scalar = EV_U8, .offset = offsetof(money_answered_income, before_source), .count = 1,
     .bounded = true, .low = MONEY_SOURCE_NONE, .high = MONEY_SOURCE_TOTALS},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(money_answered_income, reserved), .count = 5},
};

const ev_entry money_sales_put_night_income_entry = {
    .name = "money.sales_put_night_income", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(money_sales_night_income), .fields = money_sales_put_night_income_fields,
    .field_count = sizeof money_sales_put_night_income_fields / sizeof money_sales_put_night_income_fields[0]};

const ev_entry money_sales_night_visitors_set_entry = {
    .name = "money.sales_night_visitors_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(money_sales_night_visitors), .fields = money_sales_night_visitors_set_fields,
    .field_count = sizeof money_sales_night_visitors_set_fields / sizeof money_sales_night_visitors_set_fields[0]};

const ev_entry money_answered_income_entry = {
    .name = "money.answered_income", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(money_answered_income), .fields = money_answered_income_fields,
    .field_count = sizeof money_answered_income_fields / sizeof money_answered_income_fields[0]};
