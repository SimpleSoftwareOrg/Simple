#include "systems/demo_shop/till/catalog/till_catalog.h"

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"

static const ev_field till_ask_fields[] = {
    {.name = "request", .scalar = EV_U32, .offset = offsetof(till_ask, request), .count = 1},
    {.name = "order", .scalar = EV_U32, .offset = offsetof(till_ask, order), .count = 1},
    {.name = "line", .scalar = EV_U32, .offset = offsetof(till_ask, line), .count = 1},
    {.name = "payment", .scalar = EV_U32, .offset = offsetof(till_ask, payment), .count = 1},
    {.name = "cents", .scalar = EV_U32, .offset = offsetof(till_ask, cents), .count = 1},
    {.name = "act", .scalar = EV_U16, .offset = offsetof(till_ask, act), .count = 1},
    {.name = "good", .scalar = EV_U16, .offset = offsetof(till_ask, good), .count = 1},
};

static const ev_field till_answer_fields[] = {
    {.name = "request", .scalar = EV_U32, .offset = offsetof(till_answer, request), .count = 1},
    {.name = "order", .scalar = EV_U32, .offset = offsetof(till_answer, order), .count = 1},
    {.name = "line", .scalar = EV_U32, .offset = offsetof(till_answer, line), .count = 1},
    {.name = "payment", .scalar = EV_U32, .offset = offsetof(till_answer, payment), .count = 1},
    {.name = "price_cents", .scalar = EV_U32, .offset = offsetof(till_answer, price_cents), .count = 1},
    {.name = "held_cents", .scalar = EV_U32, .offset = offsetof(till_answer, held_cents), .count = 1},
    {.name = "act", .scalar = EV_U16, .offset = offsetof(till_answer, act), .count = 1},
    {.name = "outcome", .scalar = EV_U16, .offset = offsetof(till_answer, outcome), .count = 1,
     .bounded = true, .low = TILL_OUTCOME_DONE, .high = TILL_OUTCOME_NO_NUMBERS},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(till_answer, reserved), .count = 1},
};

static const ev_field till_order_opened_fields[] = {
    {.name = "order", .scalar = EV_U32, .offset = offsetof(till_order_opened, order), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "forgets", .scalar = EV_U32, .offset = offsetof(till_order_opened, forgets), .count = 1},
};

static const ev_field till_line_added_fields[] = {
    {.name = "order", .scalar = EV_U32, .offset = offsetof(till_line_added, order), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "line", .scalar = EV_U32, .offset = offsetof(till_line_added, line), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "good", .scalar = EV_U16, .offset = offsetof(till_line_added, good), .count = 1,
     .bounded = true, .low = 1, .high = TILL_GOODS},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(till_line_added, reserved), .count = 6},
};

static const ev_field till_line_removed_fields[] = {
    {.name = "order", .scalar = EV_U32, .offset = offsetof(till_line_removed, order), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "line", .scalar = EV_U32, .offset = offsetof(till_line_removed, line), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
};

static const ev_field till_payment_opened_fields[] = {
    {.name = "payment", .scalar = EV_U32, .offset = offsetof(till_payment_opened, payment), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "order", .scalar = EV_U32, .offset = offsetof(till_payment_opened, order), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "cents", .scalar = EV_U32, .offset = offsetof(till_payment_opened, cents), .count = 1,
     .bounded = true, .low = 1, .high = TILL_CENTS_MAX},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(till_payment_opened, reserved), .count = 1},
};

static const ev_field till_payment_unclear_fields[] = {
    {.name = "payment", .scalar = EV_U32, .offset = offsetof(till_payment_unclear, payment), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "outcome", .scalar = EV_U16, .offset = offsetof(till_payment_unclear, outcome), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_OUTCOME_MAX},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(till_payment_unclear, reserved), .count = 1},
};

static const ev_field till_payment_ended_fields[] = {
    {.name = "payment", .scalar = EV_U32, .offset = offsetof(till_payment_ended, payment), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "order", .scalar = EV_U32, .offset = offsetof(till_payment_ended, order), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "cents", .scalar = EV_U32, .offset = offsetof(till_payment_ended, cents), .count = 1,
     .bounded = true, .low = 1, .high = TILL_CENTS_MAX},
    {.name = "result", .scalar = EV_U16, .offset = offsetof(till_payment_ended, result), .count = 1,
     .bounded = true, .low = TILL_PAYMENT_STATE_PAID, .high = TILL_PAYMENT_STATE_UNKNOWN},
    {.name = "why", .scalar = EV_U16, .offset = offsetof(till_payment_ended, why), .count = 1,
     .bounded = true, .low = TILL_WHY_SERVICE, .high = TILL_WHY_TIME},
};

static const ev_field till_money_back_fields[] = {
    {.name = "payment", .scalar = EV_U32, .offset = offsetof(till_money_back, payment), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "order", .scalar = EV_U32, .offset = offsetof(till_money_back, order), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "cents", .scalar = EV_U32, .offset = offsetof(till_money_back, cents), .count = 1,
     .bounded = true, .low = 1, .high = TILL_CENTS_MAX},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(till_money_back, reserved), .count = 1},
};

static const ev_field till_order_closed_fields[] = {
    {.name = "order", .scalar = EV_U32, .offset = offsetof(till_order_closed, order), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(till_order_closed, reserved), .count = 1},
};

const ev_entry till_ask_entry = {
    .name = "till.ask", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(till_ask),
    .fields = till_ask_fields, .field_count = sizeof till_ask_fields / sizeof till_ask_fields[0]};

const ev_entry till_answer_entry = {
    .name = "till.answer", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(till_answer),
    .fields = till_answer_fields, .field_count = sizeof till_answer_fields / sizeof till_answer_fields[0]};

const ev_entry till_order_opened_entry = {
    .name = "till.order_opened", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(till_order_opened),
    .fields = till_order_opened_fields, .field_count = sizeof till_order_opened_fields / sizeof till_order_opened_fields[0]};

const ev_entry till_line_added_entry = {
    .name = "till.line_added", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(till_line_added),
    .fields = till_line_added_fields, .field_count = sizeof till_line_added_fields / sizeof till_line_added_fields[0]};

const ev_entry till_line_removed_entry = {
    .name = "till.line_removed", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(till_line_removed),
    .fields = till_line_removed_fields, .field_count = sizeof till_line_removed_fields / sizeof till_line_removed_fields[0]};

const ev_entry till_payment_opened_entry = {
    .name = "till.payment_opened", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(till_payment_opened),
    .fields = till_payment_opened_fields, .field_count = sizeof till_payment_opened_fields / sizeof till_payment_opened_fields[0]};

const ev_entry till_payment_unclear_entry = {
    .name = "till.payment_unclear", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(till_payment_unclear),
    .fields = till_payment_unclear_fields, .field_count = sizeof till_payment_unclear_fields / sizeof till_payment_unclear_fields[0]};

const ev_entry till_payment_ended_entry = {
    .name = "till.payment_ended", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(till_payment_ended),
    .fields = till_payment_ended_fields, .field_count = sizeof till_payment_ended_fields / sizeof till_payment_ended_fields[0]};

const ev_entry till_money_back_entry = {
    .name = "till.money_back", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(till_money_back),
    .fields = till_money_back_fields, .field_count = sizeof till_money_back_fields / sizeof till_money_back_fields[0]};

const ev_entry till_order_closed_entry = {
    .name = "till.order_closed", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(till_order_closed),
    .fields = till_order_closed_fields, .field_count = sizeof till_order_closed_fields / sizeof till_order_closed_fields[0]};

static const ev_entry *const till_entries[] = {
    &till_ask_entry,
    &till_answer_entry,
    &till_order_opened_entry,
    &till_line_added_entry,
    &till_line_removed_entry,
    &till_payment_opened_entry,
    &till_payment_unclear_entry,
    &till_payment_ended_entry,
    &till_money_back_entry,
    &till_order_closed_entry,
    &clock_tick_entry,
    &outcall_want_entry,
    &outcall_go_entry,
    &outcall_result_entry,
    &outcall_done_entry,
    &outcall_request_entry,
    &outcall_answered_entry,
    &io_blob_stored_entry,
    &clock_wake_entry,
};

static const ev_catalog *const till_libraries[] = {&clock_library, &io_library, &outcall_library};

const ev_catalog till_catalog = {
    .name = "shop.till",
    .scope = TILL_SCOPE,
    .entries = till_entries,
    .entry_count = sizeof till_entries / sizeof till_entries[0],
    .libraries = till_libraries,
    .library_count = sizeof till_libraries / sizeof till_libraries[0],
};
