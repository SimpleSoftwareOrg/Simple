#include "systems/money/money/catalog/money_catalog.h"

static const ev_field money_owners_set_fields[] = {
    {.name = "count", .scalar = EV_U8, .offset = offsetof(money_owners_set, count), .count = 1,
     .bounded = true, .low = 0, .high = MONEY_OWNERS_MAX},
    {.name = "email_1_bytes", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(money_owners_set, email_1_bytes),
     .count = 1, .bounded = true, .low = 0, .high = MONEY_OWNER_EMAIL_MAX},
    {.name = "email_2_bytes", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(money_owners_set, email_2_bytes),
     .count = 1, .bounded = true, .low = 0, .high = MONEY_OWNER_EMAIL_MAX},
    {.name = "email_3_bytes", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(money_owners_set, email_3_bytes),
     .count = 1, .bounded = true, .low = 0, .high = MONEY_OWNER_EMAIL_MAX},
    {.name = "email_4_bytes", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(money_owners_set, email_4_bytes),
     .count = 1, .bounded = true, .low = 0, .high = MONEY_OWNER_EMAIL_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(money_owners_set, reserved),
     .count = MONEY_OWNERS_SET_RESERVED_BYTES},
};

const ev_entry money_owners_set_entry = {
    .name = "money.owners_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(money_owners_set),
    .fields = money_owners_set_fields, .field_count = sizeof money_owners_set_fields / sizeof money_owners_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = MONEY_OWNERS_TAIL_MAX};
