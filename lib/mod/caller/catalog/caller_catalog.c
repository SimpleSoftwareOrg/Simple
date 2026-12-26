#include "lib/mod/caller/catalog/caller_catalog.h"

static const ev_field caller_ask_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(caller_ask, conn), .count = 1},
    {.name = "email_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(caller_ask, email_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALLER_EMAIL_MAX},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(caller_ask, name_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALLER_NAME_MAX},
    {.name = "reader", .scalar = EV_U8, .offset = offsetof(caller_ask, reader), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(caller_ask, reserved), .count = CALLER_ASK_RESERVED_BYTES},
};

static const ev_field caller_known_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(caller_known, conn), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(caller_known, person), .count = 1},
    {.name = "email_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(caller_known, email_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALLER_EMAIL_MAX},
    {.name = "reserved", .scalar = EV_U16, .role = EV_RESERVED, .offset = offsetof(caller_known, reserved), .count = 1},
};

static const ev_field caller_gone_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(caller_gone, person), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(caller_gone, reserved), .count = 1},
};

static const ev_field caller_refused_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(caller_refused, conn), .count = 1},
    {.name = "email_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(caller_refused, email_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALLER_EMAIL_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(caller_refused, reason), .count = 1,
     .bounded = true, .low = CALLER_BAD_EMAIL, .high = CALLER_NOT_ADDED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(caller_refused, reserved),
     .count = CALLER_REFUSED_RESERVED_BYTES},
};

static const ev_field caller_ask_sealed_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(caller_ask_sealed, conn), .count = 1,
     .bounded = true, .low = 1LL << CALLER_START_PLACE, .high = INT64_MAX},
    {.name = "address_digest", .scalar = EV_U8, .offset = offsetof(caller_ask_sealed, address_digest), .count = CALLER_DIGEST_BYTES},
    {.name = "waiting", .scalar = EV_U32, .offset = offsetof(caller_ask_sealed, waiting), .count = 1},
    {.name = "digest_key", .scalar = EV_U16, .offset = offsetof(caller_ask_sealed, digest_key), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "address_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(caller_ask_sealed, address_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALLER_ADDRESS_SEALED_MOST},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(caller_ask_sealed, name_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALLER_NAME_SEALED_MOST},
    {.name = "seal_version", .scalar = EV_U8, .offset = offsetof(caller_ask_sealed, seal_version), .count = 1},
    {.name = "key_sort", .scalar = EV_U8, .offset = offsetof(caller_ask_sealed, key_sort), .count = 1,
     .bounded = true, .low = CALLER_KEY_OF_WAITING, .high = CALLER_KEY_OF_WAITING},
    {.name = "caller", .scalar = EV_U8, .offset = offsetof(caller_ask_sealed, caller), .count = 1,
     .bounded = true, .low = CALLER_IS_PERSON, .high = CALLER_IS_PROGRAM},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(caller_ask_sealed, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare", .scalar = EV_U16, .offset = offsetof(caller_ask_sealed, spare), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field caller_known_sealed_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(caller_known_sealed, conn), .count = 1,
     .bounded = true, .low = 1LL << CALLER_START_PLACE, .high = INT64_MAX},
    {.name = "address_digest", .scalar = EV_U8, .offset = offsetof(caller_known_sealed, address_digest), .count = CALLER_DIGEST_BYTES},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(caller_known_sealed, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "waiting", .scalar = EV_U32, .offset = offsetof(caller_known_sealed, waiting), .count = 1},
    {.name = "digest_key", .scalar = EV_U16, .offset = offsetof(caller_known_sealed, digest_key), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "address_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(caller_known_sealed, address_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALLER_ADDRESS_SEALED_MOST},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(caller_known_sealed, name_bytes), .count = 1,
     .bounded = true, .low = 0, .high = CALLER_NAME_SEALED_MOST},
    {.name = "seal_version", .scalar = EV_U8, .offset = offsetof(caller_known_sealed, seal_version), .count = 1},
    {.name = "key_sort", .scalar = EV_U8, .offset = offsetof(caller_known_sealed, key_sort), .count = 1,
     .bounded = true, .low = CALLER_KEY_OF_PERSON, .high = CALLER_KEY_OF_WAITING},
    {.name = "is_owner", .scalar = EV_U8, .offset = offsetof(caller_known_sealed, is_owner), .count = 1,
     .bounded = true, .low = CALLER_OWNER_NOT_KNOWN, .high = CALLER_IS_OWNER},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(caller_known_sealed, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_short", .scalar = EV_U16, .offset = offsetof(caller_known_sealed, spare_short), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "waiting_free", .scalar = EV_U32, .offset = offsetof(caller_known_sealed, waiting_free), .count = 1},
};

static const ev_field caller_refused_sealed_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(caller_refused_sealed, conn), .count = 1,
     .bounded = true, .low = 1LL << CALLER_START_PLACE, .high = INT64_MAX},
    {.name = "address_digest", .scalar = EV_U8, .offset = offsetof(caller_refused_sealed, address_digest), .count = CALLER_DIGEST_BYTES},
    {.name = "waiting_free", .scalar = EV_U32, .offset = offsetof(caller_refused_sealed, waiting_free), .count = 1},
    {.name = "digest_key", .scalar = EV_U16, .offset = offsetof(caller_refused_sealed, digest_key), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(caller_refused_sealed, reason), .count = 1,
     .bounded = true, .low = CALLER_BAD_EMAIL, .high = CALLER_NOT_COMPARED},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(caller_refused_sealed, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

const ev_entry caller_ask_entry = {
    .name = "caller.ask", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(caller_ask),
    .fields = caller_ask_fields, .field_count = sizeof caller_ask_fields / sizeof caller_ask_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALLER_ASK_TAIL_MAX};

const ev_entry caller_known_entry = {
    .name = "caller.known", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(caller_known),
    .fields = caller_known_fields, .field_count = sizeof caller_known_fields / sizeof caller_known_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALLER_EMAIL_MAX};

const ev_entry caller_gone_entry = {
    .name = "caller.gone", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(caller_gone),
    .fields = caller_gone_fields, .field_count = sizeof caller_gone_fields / sizeof caller_gone_fields[0]};

const ev_entry caller_refused_entry = {
    .name = "caller.refused", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(caller_refused),
    .fields = caller_refused_fields, .field_count = sizeof caller_refused_fields / sizeof caller_refused_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALLER_EMAIL_MAX};

const ev_entry caller_ask_sealed_entry = {
    .name = "caller.ask_sealed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(caller_ask_sealed),
    .fields = caller_ask_sealed_fields, .field_count = sizeof caller_ask_sealed_fields / sizeof caller_ask_sealed_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALLER_SEALED_TAIL_MAX};

const ev_entry caller_known_sealed_entry = {
    .name = "caller.known_sealed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(caller_known_sealed),
    .fields = caller_known_sealed_fields, .field_count = sizeof caller_known_sealed_fields / sizeof caller_known_sealed_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = CALLER_SEALED_TAIL_MAX};

const ev_entry caller_refused_sealed_entry = {
    .name = "caller.refused_sealed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(caller_refused_sealed),
    .fields = caller_refused_sealed_fields, .field_count = sizeof caller_refused_sealed_fields / sizeof caller_refused_sealed_fields[0]};

static const ev_entry *const caller_entries[] = {&caller_ask_entry,        &caller_known_entry,        &caller_gone_entry,          &caller_refused_entry,
                                                 &caller_ask_sealed_entry, &caller_known_sealed_entry, &caller_refused_sealed_entry};

const ev_catalog caller_library = {
    .name = "caller",
    .scope = EV_SCOPE_LIBRARY,
    .entries = caller_entries,
    .entry_count = sizeof caller_entries / sizeof caller_entries[0],
};
