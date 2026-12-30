#include "systems/posting/editorial/catalog/editorial_catalog.h"

static const ev_field editorial_post_names_set_fields[] = {
    {.name = "post_id", .scalar = EV_U8, .offset = offsetof(editorial_post_names_set, post_id), .count = EDITORIAL_ID_BYTES},
    {.name = "event_ids", .scalar = EV_U8, .offset = offsetof(editorial_post_names_set, event_ids),
     .count = EDITORIAL_POST_NAMES_ID_BYTES},
    {.name = "count", .scalar = EV_U8, .offset = offsetof(editorial_post_names_set, count), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_POST_NAMES_MOST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(editorial_post_names_set, reserved), .count = 7},
};

const ev_entry editorial_post_names_set_entry = {
    .name = "editorial.post_names_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_post_names_set),
    .fields = editorial_post_names_set_fields,
    .field_count = sizeof editorial_post_names_set_fields / sizeof editorial_post_names_set_fields[0]};
