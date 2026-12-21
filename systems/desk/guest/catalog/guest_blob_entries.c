#include "systems/desk/guest/catalog/guest_catalog.h"

_Static_assert(sizeof(guest_input_blob_type_wanted) == GUEST_BLOB_TYPE_WANTED_BYTES, "blob_type_wanted is 48 bytes");
_Static_assert(offsetof(guest_input_blob_type_wanted, offset) == 32, "blob_type_wanted.offset at 32");
_Static_assert(offsetof(guest_input_blob_type_wanted, length) == 36, "blob_type_wanted.length at 36");
_Static_assert(offsetof(guest_input_blob_type_wanted, key_events) == 40, "blob_type_wanted.key_events at 40");
_Static_assert(offsetof(guest_input_blob_type_wanted, site_id) == 44, "blob_type_wanted.site_id at 44");
_Static_assert(offsetof(guest_input_blob_type_wanted, field_code) == 46, "blob_type_wanted.field_code at 46");
_Static_assert(offsetof(guest_input_blob_type_wanted, reserved) == 47, "blob_type_wanted.reserved at 47");

_Static_assert(sizeof(guest_input_blob_key) == GUEST_BLOB_KEY_BYTES, "blob_key is 56 bytes");
_Static_assert(offsetof(guest_input_blob_key, blob_hash) == 8, "blob_key.blob_hash at 8");
_Static_assert(offsetof(guest_input_blob_key, offset) == 40, "blob_key.offset at 40");
_Static_assert(offsetof(guest_input_blob_key, length) == 44, "blob_key.length at 44");
_Static_assert(offsetof(guest_input_blob_key, key_index) == 48, "blob_key.key_index at 48");
_Static_assert(offsetof(guest_input_blob_key, delay_us) == 52, "blob_key.delay_us at 52");

static const ev_field guest_input_blob_type_wanted_fields[] = {
    {.name = "blob_hash", .scalar = EV_U8, .offset = offsetof(guest_input_blob_type_wanted, blob_hash),
     .count = EV_BLOB_HASH_BYTES},
    {.name = "offset", .scalar = EV_U32, .offset = offsetof(guest_input_blob_type_wanted, offset), .count = 1},
    {.name = "length", .scalar = EV_U32, .offset = offsetof(guest_input_blob_type_wanted, length), .count = 1},
    {.name = "key_events", .scalar = EV_U32, .offset = offsetof(guest_input_blob_type_wanted, key_events), .count = 1},
    {.name = "site_id", .scalar = EV_U16, .offset = offsetof(guest_input_blob_type_wanted, site_id), .count = 1},
    {.name = "field_code", .scalar = EV_U8, .offset = offsetof(guest_input_blob_type_wanted, field_code), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(guest_input_blob_type_wanted, reserved), .count = 1},
};

static const ev_field guest_input_blob_key_fields[] = {
    {.name = "request_id", .scalar = EV_U64, .offset = offsetof(guest_input_blob_key, request_id), .count = 1},
    {.name = "blob_hash", .scalar = EV_U8, .offset = offsetof(guest_input_blob_key, blob_hash),
     .count = EV_BLOB_HASH_BYTES},
    {.name = "offset", .scalar = EV_U32, .offset = offsetof(guest_input_blob_key, offset), .count = 1},
    {.name = "length", .scalar = EV_U32, .offset = offsetof(guest_input_blob_key, length), .count = 1},
    {.name = "key_index", .scalar = EV_U32, .offset = offsetof(guest_input_blob_key, key_index), .count = 1},
    {.name = "delay_us", .scalar = EV_U32, .offset = offsetof(guest_input_blob_key, delay_us), .count = 1},
};

const ev_entry guest_input_blob_type_wanted_entry = {
    .name = "guest.input_blob_type_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_input_blob_type_wanted), .fields = guest_input_blob_type_wanted_fields,
    .field_count = sizeof guest_input_blob_type_wanted_fields / sizeof guest_input_blob_type_wanted_fields[0],
};

const ev_entry guest_input_blob_key_entry = {
    .name = "guest.input_blob_key", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_input_blob_key), .fields = guest_input_blob_key_fields,
    .field_count = sizeof guest_input_blob_key_fields / sizeof guest_input_blob_key_fields[0],
};

const ev_entry guest_driver_blob_key_entry = {
    .name = "guest.driver_blob_key", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(guest_input_blob_key), .fields = guest_input_blob_key_fields,
    .field_count = sizeof guest_input_blob_key_fields / sizeof guest_input_blob_key_fields[0],
};
