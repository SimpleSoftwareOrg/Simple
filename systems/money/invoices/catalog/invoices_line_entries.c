#include "systems/money/invoices/catalog/invoices_catalog.h"

static const ev_field invoices_lines_set_fields[] = {
    {.name = "invoice", .scalar = EV_U32, .offset = offsetof(invoices_lines_set, invoice), .count = 1,
     .bounded = true, .low = 1, .high = INVOICES_ID_MAX},
    {.name = "part", .scalar = EV_U8, .offset = offsetof(invoices_lines_set, part), .count = 1,
     .bounded = true, .low = 0, .high = INVOICES_LINES_PARTS_MAX - 1},
    {.name = "parts", .scalar = EV_U8, .offset = offsetof(invoices_lines_set, parts), .count = 1,
     .bounded = true, .low = 1, .high = INVOICES_LINES_PARTS_MAX},
    {.name = "count", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(invoices_lines_set, count), .count = 1,
     .bounded = true, .low = 0, .high = INVOICES_LINES_PART_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(invoices_lines_set, reserved), .count = 1},
    {.name = "issued", .scalar = EV_I32, .offset = offsetof(invoices_lines_set, issued), .count = 1,
     .bounded = true, .low = INVOICES_DAY_MIN, .high = INVOICES_DAY_MAX},
    {.name = "eik", .scalar = EV_CHAR, .offset = offsetof(invoices_lines_set, eik), .count = INVOICES_EIK_MAX},
    {.name = "reserved_tail", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(invoices_lines_set, reserved_tail),
     .count = 7},
};

static const ev_field invoices_line_fields[] = {
    {.name = "code", .scalar = EV_CHAR, .offset = offsetof(invoices_line, code), .count = INVOICES_LINE_CODE_MAX},
    {.name = "name", .scalar = EV_CHAR, .offset = offsetof(invoices_line, name), .count = INVOICES_LINE_NAME_MAX},
    {.name = "quantity_milli", .scalar = EV_I64, .offset = offsetof(invoices_line, quantity_milli), .count = 1,
     .bounded = true, .low = -INVOICES_LINE_QUANTITY_MAX, .high = INVOICES_LINE_QUANTITY_MAX},
    {.name = "net_unit_cents", .scalar = EV_I32, .offset = offsetof(invoices_line, net_unit_cents), .count = 1,
     .bounded = true, .low = -INVOICES_LINE_PRICE_MAX, .high = INVOICES_LINE_PRICE_MAX},
    {.name = "vat_permille", .scalar = EV_U16, .offset = offsetof(invoices_line, vat_permille), .count = 1,
     .bounded = true, .low = 0, .high = INVOICES_LINE_VAT_MAX},
    {.name = "unit", .scalar = EV_U8, .offset = offsetof(invoices_line, unit), .count = 1,
     .bounded = true, .low = INVOICES_UNIT_PIECE, .high = INVOICES_UNIT_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(invoices_line, reserved), .count = 9},
};

static const ev_field invoices_submit_lines_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(invoices_submit_lines, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(invoices_submit_lines, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(invoices_submit_lines, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(invoices_submit_lines, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(invoices_submit_lines, call.ticket.reserved),
     .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(invoices_submit_lines, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(invoices_submit_lines, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(invoices_submit_lines, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(invoices_submit_lines, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "invoice", .scalar = EV_U32, .offset = offsetof(invoices_submit_lines, invoice), .count = 1,
     .bounded = true, .low = 1, .high = INVOICES_ID_MAX},
    {.name = "count", .scalar = EV_U16, .role = EV_TAIL_COUNT, .offset = offsetof(invoices_submit_lines, count), .count = 1,
     .bounded = true, .low = 0, .high = INVOICES_LINES_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(invoices_submit_lines, reserved), .count = 2},
};

static const ev_field invoices_answered_lines_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(invoices_answered_lines, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(invoices_answered_lines, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(invoices_answered_lines, call.ticket.tool), .count = 1,
     .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(invoices_answered_lines, call.ticket.caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(invoices_answered_lines, call.ticket.reserved),
     .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(invoices_answered_lines, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(invoices_answered_lines, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(invoices_answered_lines, call.address.slot), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(invoices_answered_lines, call.args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "invoice", .scalar = EV_U32, .offset = offsetof(invoices_answered_lines, invoice), .count = 1,
     .bounded = true, .low = 0, .high = INVOICES_ID_MAX},
    {.name = "count", .scalar = EV_U16, .offset = offsetof(invoices_answered_lines, count), .count = 1,
     .bounded = true, .low = 0, .high = INVOICES_LINES_MAX},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(invoices_answered_lines, text_bytes),
     .count = 1, .bounded = true, .low = 0, .high = INVOICES_ANSWERED_TEXT_MAX},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(invoices_answered_lines, outcome), .count = 1,
     .bounded = true, .low = INVOICES_OUTCOME_READ, .high = INVOICES_OUTCOME_BROKEN},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(invoices_answered_lines, result), .count = 1,
     .bounded = true, .low = INVOICES_RESULT_NONE, .high = INVOICES_RESULT_UNCHANGED},
    {.name = "refusal", .scalar = EV_U8, .offset = offsetof(invoices_answered_lines, refusal), .count = 1,
     .bounded = true, .low = 0, .high = INVOICES_LINES_REFUSAL_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(invoices_answered_lines, reserved), .count = 5},
};

const ev_entry invoices_lines_set_entry = {
    .name = "invoices.lines_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(invoices_lines_set),
    .fields = invoices_lines_set_fields,
    .field_count = sizeof invoices_lines_set_fields / sizeof invoices_lines_set_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = INVOICES_LINES_PART_MAX * sizeof(invoices_line),
    .tail_record_bytes = sizeof(invoices_line), .tail_fields = invoices_line_fields,
    .tail_field_count = sizeof invoices_line_fields / sizeof invoices_line_fields[0]};

const ev_entry invoices_submit_lines_entry = {
    .name = "invoices.submit_lines", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(invoices_submit_lines),
    .fields = invoices_submit_lines_fields,
    .field_count = sizeof invoices_submit_lines_fields / sizeof invoices_submit_lines_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = INVOICES_LINES_MAX * sizeof(invoices_line),
    .tail_record_bytes = sizeof(invoices_line), .tail_fields = invoices_line_fields,
    .tail_field_count = sizeof invoices_line_fields / sizeof invoices_line_fields[0]};

const ev_entry invoices_answered_lines_entry = {
    .name = "invoices.answered_lines", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(invoices_answered_lines),
    .fields = invoices_answered_lines_fields,
    .field_count = sizeof invoices_answered_lines_fields / sizeof invoices_answered_lines_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = INVOICES_ANSWERED_TEXT_MAX};
