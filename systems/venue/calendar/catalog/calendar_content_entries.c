#include "systems/venue/calendar/catalog/calendar_catalog.h"

static const ev_field calendar_put_content_fields[] = {
    {.name = "event_id", .scalar = EV_U8, .offset = offsetof(calendar_put_content, event_id),
     .count = CALENDAR_ID_BYTES},
    {.name = "djs_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(calendar_put_content, djs_bytes),
     .count = 1, .bounded = true, .low = 0, .high = CALENDAR_DJS_MAX},
    {.name = "description_en_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(calendar_put_content, description_en_bytes), .count = 1, .bounded = true, .low = 0,
     .high = CALENDAR_DESCRIPTION_EN_MAX},
    {.name = "description_bg_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(calendar_put_content, description_bg_bytes), .count = 1, .bounded = true, .low = 0,
     .high = CALENDAR_DESCRIPTION_BG_MAX},
    {.name = "short_description_en_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(calendar_put_content, short_description_en_bytes), .count = 1, .bounded = true, .low = 0,
     .high = CALENDAR_SHORT_DESCRIPTION_EN_MAX},
    {.name = "short_description_bg_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(calendar_put_content, short_description_bg_bytes), .count = 1, .bounded = true, .low = 0,
     .high = CALENDAR_SHORT_DESCRIPTION_BG_MAX},
    {.name = "dress_code_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(calendar_put_content, dress_code_bytes), .count = 1, .bounded = true, .low = 0,
     .high = CALENDAR_DRESS_CODE_MAX},
    {.name = "dress_code_bg_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(calendar_put_content, dress_code_bg_bytes), .count = 1, .bounded = true, .low = 0,
     .high = CALENDAR_DRESS_CODE_BG_MAX},
    {.name = "cut_fields", .scalar = EV_U16, .offset = offsetof(calendar_put_content, cut_fields), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(calendar_put_content, reserved),
     .count = 8},
};

static const ev_field calendar_event_content_set_fields[] = {
    {.name = "event_id", .scalar = EV_U8, .offset = offsetof(calendar_event_content_set, event_id),
     .count = CALENDAR_ID_BYTES},
    {.name = "djs_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(calendar_event_content_set, djs_bytes), .count = 1, .bounded = true, .low = 0,
     .high = CALENDAR_DJS_MAX},
    {.name = "description_en_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(calendar_event_content_set, description_en_bytes), .count = 1, .bounded = true, .low = 0,
     .high = CALENDAR_DESCRIPTION_EN_MAX},
    {.name = "description_bg_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(calendar_event_content_set, description_bg_bytes), .count = 1, .bounded = true, .low = 0,
     .high = CALENDAR_DESCRIPTION_BG_MAX},
    {.name = "short_description_en_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(calendar_event_content_set, short_description_en_bytes), .count = 1, .bounded = true, .low = 0,
     .high = CALENDAR_SHORT_DESCRIPTION_EN_MAX},
    {.name = "short_description_bg_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(calendar_event_content_set, short_description_bg_bytes), .count = 1, .bounded = true, .low = 0,
     .high = CALENDAR_SHORT_DESCRIPTION_BG_MAX},
    {.name = "dress_code_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(calendar_event_content_set, dress_code_bytes), .count = 1, .bounded = true, .low = 0,
     .high = CALENDAR_DRESS_CODE_MAX},
    {.name = "dress_code_bg_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(calendar_event_content_set, dress_code_bg_bytes), .count = 1, .bounded = true, .low = 0,
     .high = CALENDAR_DRESS_CODE_BG_MAX},
    {.name = "cut_fields", .scalar = EV_U16, .offset = offsetof(calendar_event_content_set, cut_fields), .count = 1,
     .bounded = true, .low = 0, .high = CALENDAR_CONTENT_CUT_MASK},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(calendar_event_content_set, reserved), .count = 8},
};

static const ev_field calendar_put_tickets_fields[] = {
    {.name = "event_id", .scalar = EV_U8, .offset = offsetof(calendar_put_tickets, event_id),
     .count = CALENDAR_ID_BYTES},
    {.name = "count", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(calendar_put_tickets, count),
     .count = 1, .bounded = true, .low = 0, .high = CALENDAR_TICKETS_MAX},
    {.name = "cut", .scalar = EV_U8, .offset = offsetof(calendar_put_tickets, cut), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(calendar_put_tickets, reserved),
     .count = 6},
};

static const ev_field calendar_event_tickets_set_fields[] = {
    {.name = "event_id", .scalar = EV_U8, .offset = offsetof(calendar_event_tickets_set, event_id),
     .count = CALENDAR_ID_BYTES},
    {.name = "count", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(calendar_event_tickets_set, count),
     .count = 1, .bounded = true, .low = 0, .high = CALENDAR_TICKETS_MAX},
    {.name = "cut", .scalar = EV_U8, .offset = offsetof(calendar_event_tickets_set, cut), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(calendar_event_tickets_set, reserved), .count = 6},
};

static const ev_field calendar_put_ticket_row_fields[] = {
    {.name = "price", .scalar = EV_I64, .offset = offsetof(calendar_ticket_row, price), .count = 1},
    {.name = "per_couple", .scalar = EV_U8, .offset = offsetof(calendar_ticket_row, per_couple), .count = 1},
    {.name = "en_len", .scalar = EV_U8, .offset = offsetof(calendar_ticket_row, en_len), .count = 1},
    {.name = "bg_len", .scalar = EV_U8, .offset = offsetof(calendar_ticket_row, bg_len), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(calendar_ticket_row, reserved),
     .count = 5},
    {.name = "name_en", .scalar = EV_CHAR, .offset = offsetof(calendar_ticket_row, name_en),
     .count = CALENDAR_TICKET_NAME_EN_MAX},
    {.name = "name_bg", .scalar = EV_CHAR, .offset = offsetof(calendar_ticket_row, name_bg),
     .count = CALENDAR_TICKET_NAME_BG_MAX},
};

static const ev_field calendar_set_ticket_row_fields[] = {
    {.name = "price", .scalar = EV_I64, .offset = offsetof(calendar_ticket_row, price), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "per_couple", .scalar = EV_U8, .offset = offsetof(calendar_ticket_row, per_couple), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "en_len", .scalar = EV_U8, .offset = offsetof(calendar_ticket_row, en_len), .count = 1,
     .bounded = true, .low = 0, .high = CALENDAR_TICKET_NAME_EN_MAX},
    {.name = "bg_len", .scalar = EV_U8, .offset = offsetof(calendar_ticket_row, bg_len), .count = 1,
     .bounded = true, .low = 0, .high = CALENDAR_TICKET_NAME_BG_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(calendar_ticket_row, reserved),
     .count = 5},
    {.name = "name_en", .scalar = EV_CHAR, .offset = offsetof(calendar_ticket_row, name_en),
     .count = CALENDAR_TICKET_NAME_EN_MAX},
    {.name = "name_bg", .scalar = EV_CHAR, .offset = offsetof(calendar_ticket_row, name_bg),
     .count = CALENDAR_TICKET_NAME_BG_MAX},
};

static const ev_field calendar_put_images_fields[] = {
    {.name = "event_id", .scalar = EV_U8, .offset = offsetof(calendar_put_images, event_id),
     .count = CALENDAR_ID_BYTES},
    {.name = "count", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(calendar_put_images, count),
     .count = 1, .bounded = true, .low = 0, .high = CALENDAR_IMAGES_MAX},
    {.name = "cut", .scalar = EV_U8, .offset = offsetof(calendar_put_images, cut), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(calendar_put_images, reserved),
     .count = 6},
};

static const ev_field calendar_event_images_set_fields[] = {
    {.name = "event_id", .scalar = EV_U8, .offset = offsetof(calendar_event_images_set, event_id),
     .count = CALENDAR_ID_BYTES},
    {.name = "count", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(calendar_event_images_set, count),
     .count = 1, .bounded = true, .low = 0, .high = CALENDAR_IMAGES_MAX},
    {.name = "cut", .scalar = EV_U8, .offset = offsetof(calendar_event_images_set, cut), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(calendar_event_images_set, reserved), .count = 6},
};

static const ev_field calendar_put_image_row_fields[] = {
    {.name = "order", .scalar = EV_U16, .offset = offsetof(calendar_image_row, order), .count = 1},
    {.name = "var_len", .scalar = EV_U8, .offset = offsetof(calendar_image_row, var_len), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(calendar_image_row, reserved),
     .count = 1},
    {.name = "url_len", .scalar = EV_U16, .offset = offsetof(calendar_image_row, url_len), .count = 1},
    {.name = "pad", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(calendar_image_row, pad), .count = 2},
    {.name = "variant", .scalar = EV_CHAR, .offset = offsetof(calendar_image_row, variant),
     .count = CALENDAR_IMAGE_VARIANT_MAX},
    {.name = "url", .scalar = EV_CHAR, .offset = offsetof(calendar_image_row, url), .count = CALENDAR_IMAGE_URL_MAX},
};

static const ev_field calendar_set_image_row_fields[] = {
    {.name = "order", .scalar = EV_U16, .offset = offsetof(calendar_image_row, order), .count = 1},
    {.name = "var_len", .scalar = EV_U8, .offset = offsetof(calendar_image_row, var_len), .count = 1,
     .bounded = true, .low = 1, .high = CALENDAR_IMAGE_VARIANT_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(calendar_image_row, reserved),
     .count = 1},
    {.name = "url_len", .scalar = EV_U16, .offset = offsetof(calendar_image_row, url_len), .count = 1,
     .bounded = true, .low = 9, .high = CALENDAR_IMAGE_URL_MAX},
    {.name = "pad", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(calendar_image_row, pad), .count = 2},
    {.name = "variant", .scalar = EV_CHAR, .offset = offsetof(calendar_image_row, variant),
     .count = CALENDAR_IMAGE_VARIANT_MAX},
    {.name = "url", .scalar = EV_CHAR, .offset = offsetof(calendar_image_row, url), .count = CALENDAR_IMAGE_URL_MAX},
};

const ev_entry calendar_put_content_entry = {
    .name = "calendar.put_content", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(calendar_put_content), .fields = calendar_put_content_fields,
    .field_count = sizeof calendar_put_content_fields / sizeof calendar_put_content_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALENDAR_CONTENT_TAIL_MAX};

const ev_entry calendar_event_content_set_entry = {
    .name = "calendar.event_content_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(calendar_event_content_set), .fields = calendar_event_content_set_fields,
    .field_count = sizeof calendar_event_content_set_fields / sizeof calendar_event_content_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALENDAR_CONTENT_TAIL_MAX};

const ev_entry calendar_put_tickets_entry = {
    .name = "calendar.put_tickets", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(calendar_put_tickets), .fields = calendar_put_tickets_fields,
    .field_count = sizeof calendar_put_tickets_fields / sizeof calendar_put_tickets_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = CALENDAR_TICKETS_TAIL_MAX,
    .tail_record_bytes = sizeof(calendar_ticket_row), .tail_fields = calendar_put_ticket_row_fields,
    .tail_field_count = sizeof calendar_put_ticket_row_fields / sizeof calendar_put_ticket_row_fields[0]};

const ev_entry calendar_event_tickets_set_entry = {
    .name = "calendar.event_tickets_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(calendar_event_tickets_set), .fields = calendar_event_tickets_set_fields,
    .field_count = sizeof calendar_event_tickets_set_fields / sizeof calendar_event_tickets_set_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = CALENDAR_TICKETS_TAIL_MAX,
    .tail_record_bytes = sizeof(calendar_ticket_row), .tail_fields = calendar_set_ticket_row_fields,
    .tail_field_count = sizeof calendar_set_ticket_row_fields / sizeof calendar_set_ticket_row_fields[0]};

const ev_entry calendar_put_images_entry = {
    .name = "calendar.put_images", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(calendar_put_images), .fields = calendar_put_images_fields,
    .field_count = sizeof calendar_put_images_fields / sizeof calendar_put_images_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = CALENDAR_IMAGES_TAIL_MAX,
    .tail_record_bytes = sizeof(calendar_image_row), .tail_fields = calendar_put_image_row_fields,
    .tail_field_count = sizeof calendar_put_image_row_fields / sizeof calendar_put_image_row_fields[0]};

const ev_entry calendar_event_images_set_entry = {
    .name = "calendar.event_images_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(calendar_event_images_set), .fields = calendar_event_images_set_fields,
    .field_count = sizeof calendar_event_images_set_fields / sizeof calendar_event_images_set_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = CALENDAR_IMAGES_TAIL_MAX,
    .tail_record_bytes = sizeof(calendar_image_row), .tail_fields = calendar_set_image_row_fields,
    .tail_field_count = sizeof calendar_set_image_row_fields / sizeof calendar_set_image_row_fields[0]};

static const ev_field calendar_content_answered_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(calendar_content_answered, call.ticket.conn),
     .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(calendar_content_answered, call.ticket.person),
     .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(calendar_content_answered, call.ticket.tool),
     .count = 1, .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(calendar_content_answered, call.ticket.caller),
     .count = 1, .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(calendar_content_answered, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(calendar_content_answered, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16,
     .offset = offsetof(calendar_content_answered, call.address.system), .count = 1, .bounded = true, .low = 1,
     .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(calendar_content_answered, call.address.slot),
     .count = 1, .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(calendar_content_answered, call.args_bytes),
     .count = 1, .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "event_id", .scalar = EV_U8, .offset = offsetof(calendar_content_answered, event_id),
     .count = CALENDAR_ID_BYTES},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(calendar_content_answered, text_bytes), .count = 1, .bounded = true, .low = 0,
     .high = CALENDAR_ANSWERED_TEXT_MAX},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(calendar_content_answered, outcome), .count = 1,
     .bounded = true, .low = CALENDAR_CONTENT_OUTCOME_CONTENT, .high = CALENDAR_CONTENT_OUTCOME_BROKEN},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(calendar_content_answered, reserved), .count = 5},
};

const ev_entry calendar_content_answered_entry = {
    .name = "calendar.content_answered", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(calendar_content_answered), .fields = calendar_content_answered_fields,
    .field_count = sizeof calendar_content_answered_fields / sizeof calendar_content_answered_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALENDAR_ANSWERED_TEXT_MAX};
