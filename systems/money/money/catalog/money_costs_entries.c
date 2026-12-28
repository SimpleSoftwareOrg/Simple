#include "systems/money/money/catalog/money_catalog.h"

static const ev_field money_costs_bill_row_fields[] = {
    {.name = "day", .scalar = EV_I32, .offset = offsetof(money_costs_bill_row, day), .count = 1,
     .bounded = true, .low = MONEY_NIGHT_MIN, .high = MONEY_NIGHT_MAX},
    {.name = "part", .scalar = EV_U8, .offset = offsetof(money_costs_bill_row, part), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(money_costs_bill_row, reserved), .count = 3},
    {.name = "event", .scalar = EV_U8, .offset = offsetof(money_costs_bill_row, event), .count = MONEY_COSTS_ID_BYTES},
    {.name = "cents", .scalar = EV_I64, .offset = offsetof(money_costs_bill_row, cents), .count = 1,
     .bounded = true, .low = -MONEY_COSTS_CENTS_MAX, .high = MONEY_COSTS_CENTS_MAX},
};

static const ev_field money_costs_line_added_fields[] = {
    {.name = "fact", .scalar = EV_U32, .offset = offsetof(money_costs_line_added, fact), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_COSTS_FACT_MAX},
    {.name = "line", .scalar = EV_U32, .offset = offsetof(money_costs_line_added, line), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_COSTS_LINE_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(money_costs_line_added, person), .count = 1},
    {.name = "how", .scalar = EV_U8, .offset = offsetof(money_costs_line_added, how), .count = 1,
     .bounded = true, .low = MONEY_COSTS_PER_PERSON_NIGHT, .high = MONEY_COSTS_SHARE_OF_DOOR},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(money_costs_line_added, result), .count = 1,
     .bounded = true, .low = MONEY_COSTS_IS_COST, .high = MONEY_COSTS_IS_ONCE},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(money_costs_line_added, name_bytes), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_COSTS_NAME_MAX},
};

const ev_entry money_costs_line_added_entry = {
    .name = "money.costs_line_added", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(money_costs_line_added),
    .fields = money_costs_line_added_fields, .field_count = sizeof money_costs_line_added_fields / sizeof money_costs_line_added_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = MONEY_COSTS_NAME_MAX};

static const ev_field money_costs_line_renamed_fields[] = {
    {.name = "fact", .scalar = EV_U32, .offset = offsetof(money_costs_line_renamed, fact), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_COSTS_FACT_MAX},
    {.name = "line", .scalar = EV_U32, .offset = offsetof(money_costs_line_renamed, line), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_COSTS_LINE_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(money_costs_line_renamed, person), .count = 1},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(money_costs_line_renamed, name_bytes), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_COSTS_NAME_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(money_costs_line_renamed, reserved), .count = 2},
};

const ev_entry money_costs_line_renamed_entry = {
    .name = "money.costs_line_renamed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(money_costs_line_renamed),
    .fields = money_costs_line_renamed_fields, .field_count = sizeof money_costs_line_renamed_fields / sizeof money_costs_line_renamed_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = MONEY_COSTS_NAME_MAX};

static const ev_field money_costs_position_set_fields[] = {
    {.name = "fact", .scalar = EV_U32, .offset = offsetof(money_costs_position_set, fact), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_COSTS_FACT_MAX},
    {.name = "line", .scalar = EV_U32, .offset = offsetof(money_costs_position_set, line), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_COSTS_LINE_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(money_costs_position_set, person), .count = 1},
    {.name = "since_day", .scalar = EV_I32, .offset = offsetof(money_costs_position_set, since_day), .count = 1,
     .bounded = true, .low = MONEY_NIGHT_MIN, .high = MONEY_NIGHT_MAX},
    {.name = "position", .scalar = EV_U8, .offset = offsetof(money_costs_position_set, position), .count = 1},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(money_costs_position_set, state), .count = 1,
     .bounded = true, .low = MONEY_COSTS_POSITION_IS_SET, .high = MONEY_COSTS_POSITION_IS_ENDED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(money_costs_position_set, reserved), .count = 2},
};

const ev_entry money_costs_position_set_entry = {
    .name = "money.costs_position_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(money_costs_position_set),
    .fields = money_costs_position_set_fields, .field_count = sizeof money_costs_position_set_fields / sizeof money_costs_position_set_fields[0]};

static const ev_field money_costs_rate_set_fields[] = {
    {.name = "fact", .scalar = EV_U32, .offset = offsetof(money_costs_rate_set, fact), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_COSTS_FACT_MAX},
    {.name = "line", .scalar = EV_U32, .offset = offsetof(money_costs_rate_set, line), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_COSTS_LINE_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(money_costs_rate_set, person), .count = 1},
    {.name = "since_day", .scalar = EV_I32, .offset = offsetof(money_costs_rate_set, since_day), .count = 1,
     .bounded = true, .low = MONEY_NIGHT_MIN, .high = MONEY_NIGHT_MAX},
    {.name = "replaces", .scalar = EV_U32, .offset = offsetof(money_costs_rate_set, replaces), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_COSTS_FACT_MAX},
    {.name = "vat", .scalar = EV_U16, .offset = offsetof(money_costs_rate_set, vat), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_COSTS_VAT_MAX},
    {.name = "reason_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(money_costs_rate_set, reason_bytes), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_COSTS_REASON_MAX},
    {.name = "series", .scalar = EV_U8, .offset = offsetof(money_costs_rate_set, series), .count = MONEY_COSTS_ID_BYTES},
    {.name = "amount_days", .scalar = EV_U8, .offset = offsetof(money_costs_rate_set, amount_days), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_COSTS_WEEKDAYS_ALL},
    {.name = "none_days", .scalar = EV_U8, .offset = offsetof(money_costs_rate_set, none_days), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_COSTS_WEEKDAYS_ALL},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(money_costs_rate_set, state), .count = 1,
     .bounded = true, .low = MONEY_COSTS_RATE_IS_SET, .high = MONEY_COSTS_RATE_IS_ENDED},
    {.name = "paid", .scalar = EV_U8, .offset = offsetof(money_costs_rate_set, paid), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_COSTS_PAID_BANK},
    {.name = "estimated", .scalar = EV_U8, .offset = offsetof(money_costs_rate_set, estimated), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(money_costs_rate_set, reserved), .count = 3},
    {.name = "amounts", .scalar = EV_I64, .offset = offsetof(money_costs_rate_set, amounts), .count = MONEY_COSTS_WEEKDAYS,
     .bounded = true, .low = -MONEY_COSTS_CENTS_MAX, .high = MONEY_COSTS_CENTS_MAX},
};

const ev_entry money_costs_rate_set_entry = {
    .name = "money.costs_rate_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(money_costs_rate_set),
    .fields = money_costs_rate_set_fields, .field_count = sizeof money_costs_rate_set_fields / sizeof money_costs_rate_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = MONEY_COSTS_REASON_MAX};

static const ev_field money_costs_usual_set_fields[] = {
    {.name = "fact", .scalar = EV_U32, .offset = offsetof(money_costs_usual_set, fact), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_COSTS_FACT_MAX},
    {.name = "line", .scalar = EV_U32, .offset = offsetof(money_costs_usual_set, line), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_COSTS_LINE_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(money_costs_usual_set, person), .count = 1},
    {.name = "since_day", .scalar = EV_I32, .offset = offsetof(money_costs_usual_set, since_day), .count = 1,
     .bounded = true, .low = MONEY_NIGHT_MIN, .high = MONEY_NIGHT_MAX},
    {.name = "number", .scalar = EV_U32, .offset = offsetof(money_costs_usual_set, number), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_COSTS_NUMBER_MAX},
    {.name = "replaces", .scalar = EV_U32, .offset = offsetof(money_costs_usual_set, replaces), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_COSTS_FACT_MAX},
    {.name = "series", .scalar = EV_U8, .offset = offsetof(money_costs_usual_set, series), .count = MONEY_COSTS_ID_BYTES},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(money_costs_usual_set, state), .count = 1,
     .bounded = true, .low = MONEY_COSTS_USUAL_IS_SET, .high = MONEY_COSTS_USUAL_IS_WITHDRAWN},
    {.name = "days", .scalar = EV_U8, .offset = offsetof(money_costs_usual_set, days), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_COSTS_WEEKDAYS_ALL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(money_costs_usual_set, reserved), .count = 6},
};

const ev_entry money_costs_usual_set_entry = {
    .name = "money.costs_usual_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(money_costs_usual_set),
    .fields = money_costs_usual_set_fields, .field_count = sizeof money_costs_usual_set_fields / sizeof money_costs_usual_set_fields[0]};

static const ev_field money_costs_entry_set_fields[] = {
    {.name = "fact", .scalar = EV_U32, .offset = offsetof(money_costs_entry_set, fact), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_COSTS_FACT_MAX},
    {.name = "line", .scalar = EV_U32, .offset = offsetof(money_costs_entry_set, line), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_COSTS_LINE_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(money_costs_entry_set, person), .count = 1},
    {.name = "day", .scalar = EV_I32, .offset = offsetof(money_costs_entry_set, day), .count = 1,
     .bounded = true, .low = MONEY_NIGHT_MIN, .high = MONEY_NIGHT_MAX},
    {.name = "replaces", .scalar = EV_U32, .offset = offsetof(money_costs_entry_set, replaces), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_COSTS_FACT_MAX},
    {.name = "number", .scalar = EV_U32, .offset = offsetof(money_costs_entry_set, number), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_COSTS_NUMBER_MAX},
    {.name = "amount_cents", .scalar = EV_I64, .offset = offsetof(money_costs_entry_set, amount_cents), .count = 1,
     .bounded = true, .low = -MONEY_COSTS_CENTS_MAX, .high = MONEY_COSTS_CENTS_MAX},
    {.name = "event", .scalar = EV_U8, .offset = offsetof(money_costs_entry_set, event), .count = MONEY_COSTS_ID_BYTES},
    {.name = "vat", .scalar = EV_U16, .offset = offsetof(money_costs_entry_set, vat), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_COSTS_VAT_MAX},
    {.name = "reason_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(money_costs_entry_set, reason_bytes), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_COSTS_REASON_MAX},
    {.name = "part", .scalar = EV_U8, .offset = offsetof(money_costs_entry_set, part), .count = 1},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(money_costs_entry_set, state), .count = 1,
     .bounded = true, .low = MONEY_COSTS_ENTRY_ESTIMATED, .high = MONEY_COSTS_ENTRY_TAKEN_BACK},
    {.name = "has_number", .scalar = EV_U8, .offset = offsetof(money_costs_entry_set, has_number), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "paid", .scalar = EV_U8, .offset = offsetof(money_costs_entry_set, paid), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_COSTS_PAID_BANK},
};

const ev_entry money_costs_entry_set_entry = {
    .name = "money.costs_entry_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(money_costs_entry_set),
    .fields = money_costs_entry_set_fields, .field_count = sizeof money_costs_entry_set_fields / sizeof money_costs_entry_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = MONEY_COSTS_REASON_MAX};

static const ev_field money_costs_bill_set_fields[] = {
    {.name = "fact", .scalar = EV_U32, .offset = offsetof(money_costs_bill_set, fact), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_COSTS_FACT_MAX},
    {.name = "line", .scalar = EV_U32, .offset = offsetof(money_costs_bill_set, line), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_COSTS_LINE_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(money_costs_bill_set, person), .count = 1},
    {.name = "invoice", .scalar = EV_U32, .offset = offsetof(money_costs_bill_set, invoice), .count = 1},
    {.name = "net_cents", .scalar = EV_I64, .offset = offsetof(money_costs_bill_set, net_cents), .count = 1,
     .bounded = true, .low = -MONEY_COSTS_CENTS_MAX, .high = MONEY_COSTS_CENTS_MAX},
    {.name = "count", .scalar = EV_U16, .role = EV_TAIL_COUNT, .offset = offsetof(money_costs_bill_set, count), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_COSTS_ROWS_MAX},
    {.name = "reason_bytes", .scalar = EV_U16, .offset = offsetof(money_costs_bill_set, reason_bytes), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_COSTS_REASON_MAX},
    {.name = "credits", .scalar = EV_U32, .offset = offsetof(money_costs_bill_set, credits), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_COSTS_FACT_MAX},
    {.name = "reason", .scalar = EV_CHAR, .offset = offsetof(money_costs_bill_set, reason), .count = MONEY_COSTS_REASON_MAX},
};

const ev_entry money_costs_bill_set_entry = {
    .name = "money.costs_bill_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(money_costs_bill_set),
    .fields = money_costs_bill_set_fields, .field_count = sizeof money_costs_bill_set_fields / sizeof money_costs_bill_set_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = MONEY_COSTS_ROWS_MAX * sizeof(money_costs_bill_row),
    .tail_record_bytes = sizeof(money_costs_bill_row), .tail_fields = money_costs_bill_row_fields,
    .tail_field_count = sizeof money_costs_bill_row_fields / sizeof money_costs_bill_row_fields[0]};

static const ev_field money_costs_bill_withdrawn_fields[] = {
    {.name = "fact", .scalar = EV_U32, .offset = offsetof(money_costs_bill_withdrawn, fact), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_COSTS_FACT_MAX},
    {.name = "line", .scalar = EV_U32, .offset = offsetof(money_costs_bill_withdrawn, line), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_COSTS_LINE_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(money_costs_bill_withdrawn, person), .count = 1},
    {.name = "bill", .scalar = EV_U32, .offset = offsetof(money_costs_bill_withdrawn, bill), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_COSTS_FACT_MAX},
    {.name = "reason_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(money_costs_bill_withdrawn, reason_bytes), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_COSTS_REASON_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(money_costs_bill_withdrawn, reserved), .count = 6},
};

const ev_entry money_costs_bill_withdrawn_entry = {
    .name = "money.costs_bill_withdrawn", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(money_costs_bill_withdrawn),
    .fields = money_costs_bill_withdrawn_fields, .field_count = sizeof money_costs_bill_withdrawn_fields / sizeof money_costs_bill_withdrawn_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = MONEY_COSTS_REASON_MAX};

static const ev_field money_costs_income_vat_set_fields[] = {
    {.name = "fact", .scalar = EV_U32, .offset = offsetof(money_costs_income_vat_set, fact), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_COSTS_FACT_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(money_costs_income_vat_set, person), .count = 1},
    {.name = "since_day", .scalar = EV_I32, .offset = offsetof(money_costs_income_vat_set, since_day), .count = 1,
     .bounded = true, .low = MONEY_NIGHT_MIN, .high = MONEY_NIGHT_MAX},
    {.name = "replaces", .scalar = EV_U32, .offset = offsetof(money_costs_income_vat_set, replaces), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_COSTS_FACT_MAX},
    {.name = "bar_vat", .scalar = EV_U16, .offset = offsetof(money_costs_income_vat_set, bar_vat), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_COSTS_VAT_MAX},
    {.name = "door_vat", .scalar = EV_U16, .offset = offsetof(money_costs_income_vat_set, door_vat), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_COSTS_VAT_MAX},
    {.name = "other_vat", .scalar = EV_U16, .offset = offsetof(money_costs_income_vat_set, other_vat), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_COSTS_VAT_MAX},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(money_costs_income_vat_set, state), .count = 1,
     .bounded = true, .low = MONEY_COSTS_INCOME_VAT_IS_SET, .high = MONEY_COSTS_INCOME_VAT_IS_WITHDRAWN},
    {.name = "said", .scalar = EV_U8, .offset = offsetof(money_costs_income_vat_set, said), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_COSTS_INCOME_ALL},
};

const ev_entry money_costs_income_vat_set_entry = {
    .name = "money.costs_income_vat_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(money_costs_income_vat_set),
    .fields = money_costs_income_vat_set_fields, .field_count = sizeof money_costs_income_vat_set_fields / sizeof money_costs_income_vat_set_fields[0]};

static const ev_field money_costs_person_set_fields[] = {
    {.name = "fact", .scalar = EV_U32, .offset = offsetof(money_costs_person_set, fact), .count = 1,
     .bounded = true, .low = 1, .high = MONEY_COSTS_FACT_MAX},
    {.name = "line", .scalar = EV_U32, .offset = offsetof(money_costs_person_set, line), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_COSTS_LINE_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(money_costs_person_set, person), .count = 1},
    {.name = "since_day", .scalar = EV_I32, .offset = offsetof(money_costs_person_set, since_day), .count = 1,
     .bounded = true, .low = MONEY_NIGHT_MIN, .high = MONEY_NIGHT_MAX},
    {.name = "whom", .scalar = EV_U32, .offset = offsetof(money_costs_person_set, whom), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "replaces", .scalar = EV_U32, .offset = offsetof(money_costs_person_set, replaces), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_COSTS_FACT_MAX},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(money_costs_person_set, state), .count = 1,
     .bounded = true, .low = MONEY_COSTS_PERSON_IS_COVERED, .high = MONEY_COSTS_PERSON_COUNTS_AGAIN},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(money_costs_person_set, reserved), .count = 3},
};

const ev_entry money_costs_person_set_entry = {
    .name = "money.costs_person_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(money_costs_person_set),
    .fields = money_costs_person_set_fields, .field_count = sizeof money_costs_person_set_fields / sizeof money_costs_person_set_fields[0]};
