#include "systems/posting/editorial/catalog/editorial_catalog.h"

static const ev_field editorial_channel_set_fields[] = {
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_channel_set, channel), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_CHANNELS_MAX},
    {.name = "mode", .scalar = EV_U8, .offset = offsetof(editorial_channel_set, mode), .count = 1,
     .bounded = true, .low = EDITORIAL_MODE_API, .high = EDITORIAL_MODE_DESK},
    {.name = "enabled", .scalar = EV_U8, .offset = offsetof(editorial_channel_set, enabled), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "lang_count", .scalar = EV_U8, .offset = offsetof(editorial_channel_set, lang_count), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_LANGS_MAX},
    {.name = "name_bytes", .scalar = EV_U8, .role = EV_TAIL_PART,
     .offset = offsetof(editorial_channel_set, name_bytes), .count = 1, .bounded = true, .low = 1,
     .high = EDITORIAL_CHANNEL_NAME_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_channel_set, reserved), .count = 3},
};

static const ev_field editorial_route_set_fields[] = {
    {.name = "lead_s", .scalar = EV_U32, .offset = offsetof(editorial_route_set, lead_s), .count = 1},
    {.name = "route_id", .scalar = EV_U16, .offset = offsetof(editorial_route_set, route_id), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_ROUTES_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_route_set, channel), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_CHANNELS_MAX},
    {.name = "brand", .scalar = EV_U8, .offset = offsetof(editorial_route_set, brand), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_BRANDS_MAX},
    {.name = "kind_mask", .scalar = EV_U8, .offset = offsetof(editorial_route_set, kind_mask), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_KIND_MASK_MAX},
    {.name = "enabled", .scalar = EV_U8, .offset = offsetof(editorial_route_set, enabled), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "lang", .scalar = EV_CHAR, .offset = offsetof(editorial_route_set, lang),
     .count = EDITORIAL_LANG_BYTES},
    {.name = "flags", .scalar = EV_U8, .offset = offsetof(editorial_route_set, flags), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_ROUTE_FLAGS_ALL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_route_set, reserved), .count = 3},
};

static const ev_field editorial_channel_desc_fields[] = {
    {.name = "text_max_chars", .scalar = EV_U32, .offset = offsetof(editorial_channel_desc, text_max_chars),
     .count = 1},
    {.name = "caption_max_chars", .scalar = EV_U32,
     .offset = offsetof(editorial_channel_desc, caption_max_chars), .count = 1},
    {.name = "image_max_bytes", .scalar = EV_U32,
     .offset = offsetof(editorial_channel_desc, image_max_bytes), .count = 1},
    {.name = "sched_min_s", .scalar = EV_U32, .offset = offsetof(editorial_channel_desc, sched_min_s),
     .count = 1},
    {.name = "sched_max_s", .scalar = EV_U32, .offset = offsetof(editorial_channel_desc, sched_max_s),
     .count = 1},
    {.name = "rate_per_day", .scalar = EV_U32, .offset = offsetof(editorial_channel_desc, rate_per_day),
     .count = 1},
    {.name = "rate_per_hour", .scalar = EV_U32, .offset = offsetof(editorial_channel_desc, rate_per_hour),
     .count = 1},
    {.name = "min_gap_s", .scalar = EV_U32, .offset = offsetof(editorial_channel_desc, min_gap_s), .count = 1},
    {.name = "flags", .scalar = EV_U16, .offset = offsetof(editorial_channel_desc, flags), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_CHAN_FLAGS_ALL},
    {.name = "media_formats", .scalar = EV_U16, .offset = offsetof(editorial_channel_desc, media_formats),
     .count = 1, .bounded = true, .low = 0, .high = EDITORIAL_MEDIA_ALL},
    {.name = "title_max_chars", .scalar = EV_U16,
     .offset = offsetof(editorial_channel_desc, title_max_chars), .count = 1},
    {.name = "hashtag_max", .scalar = EV_U16, .offset = offsetof(editorial_channel_desc, hashtag_max),
     .count = 1},
    {.name = "image_min_width", .scalar = EV_U16,
     .offset = offsetof(editorial_channel_desc, image_min_width), .count = 1},
    {.name = "image_min_height", .scalar = EV_U16,
     .offset = offsetof(editorial_channel_desc, image_min_height), .count = 1},
    {.name = "aspect_min_x1000", .scalar = EV_U16,
     .offset = offsetof(editorial_channel_desc, aspect_min_x1000), .count = 1},
    {.name = "aspect_max_x1000", .scalar = EV_U16,
     .offset = offsetof(editorial_channel_desc, aspect_max_x1000), .count = 1},
    {.name = "aspect_pref_x1000", .scalar = EV_U16,
     .offset = offsetof(editorial_channel_desc, aspect_pref_x1000), .count = 1},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_channel_desc, channel), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_CHANNELS_MAX},
    {.name = "mode", .scalar = EV_U8, .offset = offsetof(editorial_channel_desc, mode), .count = 1,
     .bounded = true, .low = EDITORIAL_MODE_API, .high = EDITORIAL_MODE_DESK},
    {.name = "outcome_class", .scalar = EV_U8, .offset = offsetof(editorial_channel_desc, outcome_class),
     .count = 1, .bounded = true, .low = EDITORIAL_CLASS_MANUAL, .high = EDITORIAL_CLASS_DESK},
    {.name = "service", .scalar = EV_U8, .offset = offsetof(editorial_channel_desc, service), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_SERVICES_MAX},
    {.name = "enabled", .scalar = EV_U8, .offset = offsetof(editorial_channel_desc, enabled), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "image_rule", .scalar = EV_U8, .offset = offsetof(editorial_channel_desc, image_rule), .count = 1,
     .bounded = true, .low = EDITORIAL_IMAGE_NONE, .high = EDITORIAL_IMAGE_PATH},
    {.name = "image_min", .scalar = EV_U8, .offset = offsetof(editorial_channel_desc, image_min), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_DESC_IMAGES_MAX},
    {.name = "image_max", .scalar = EV_U8, .offset = offsetof(editorial_channel_desc, image_max), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_DESC_IMAGES_MAX},
    {.name = "lang_count", .scalar = EV_U8, .offset = offsetof(editorial_channel_desc, lang_count), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_LANGS_MAX},
    {.name = "name_bytes", .scalar = EV_U8, .role = EV_TAIL_PART,
     .offset = offsetof(editorial_channel_desc, name_bytes), .count = 1, .bounded = true, .low = 1,
     .high = EDITORIAL_CHANNEL_NAME_MAX},
    {.name = "langs", .scalar = EV_CHAR, .offset = offsetof(editorial_channel_desc, langs),
     .count = EDITORIAL_LANGS_BYTES},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_channel_desc, reserved), .count = 4},
};

static const ev_field editorial_rejected_fields[] = {
    {.name = "subject", .scalar = EV_U8, .offset = offsetof(editorial_rejected, subject),
     .count = EDITORIAL_ID_BYTES},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(editorial_rejected, reason), .count = 1,
     .bounded = true, .low = EDITORIAL_REJECTED_FULL, .high = EDITORIAL_REJECTED_BAD_RULE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_rejected, reserved), .count = 7},
};

const ev_entry editorial_channel_set_entry = {
    .name = "editorial.channel_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_channel_set),
    .fields = editorial_channel_set_fields, .field_count = sizeof editorial_channel_set_fields / sizeof editorial_channel_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EDITORIAL_CHANNEL_NAME_MAX};

const ev_entry editorial_route_set_entry = {
    .name = "editorial.route_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_route_set),
    .fields = editorial_route_set_fields,
    .field_count = sizeof editorial_route_set_fields / sizeof editorial_route_set_fields[0]};

const ev_entry editorial_channel_desc_entry = {
    .name = "editorial.channel_desc", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_channel_desc),
    .fields = editorial_channel_desc_fields, .field_count = sizeof editorial_channel_desc_fields / sizeof editorial_channel_desc_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EDITORIAL_CHANNEL_NAME_MAX};

static const ev_field editorial_route_ids_set_fields[] = {
    {.name = "route_id", .scalar = EV_U16, .offset = offsetof(editorial_route_ids_set, route_id), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_ROUTES_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_route_ids_set, channel), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_CHANNELS_MAX},
    {.name = "id_count", .scalar = EV_U8, .offset = offsetof(editorial_route_ids_set, id_count), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_ROUTE_IDS_MAX},
    {.name = "kinds", .scalar = EV_U8, .offset = offsetof(editorial_route_ids_set, kinds),
     .count = EDITORIAL_ROUTE_IDS_MAX, .bounded = true, .low = EDITORIAL_ROUTE_ID_NONE,
     .high = EDITORIAL_ROUTE_ID_KIND_MAX},
    {.name = "len_0", .scalar = EV_U8, .role = EV_TAIL_PART,
     .offset = offsetof(editorial_route_ids_set, len_0), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_ROUTE_ID_BYTES_MAX},
    {.name = "len_1", .scalar = EV_U8, .role = EV_TAIL_PART,
     .offset = offsetof(editorial_route_ids_set, len_1), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_ROUTE_ID_BYTES_MAX},
    {.name = "len_2", .scalar = EV_U8, .role = EV_TAIL_PART,
     .offset = offsetof(editorial_route_ids_set, len_2), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_ROUTE_ID_BYTES_MAX},
    {.name = "len_3", .scalar = EV_U8, .role = EV_TAIL_PART,
     .offset = offsetof(editorial_route_ids_set, len_3), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_ROUTE_ID_BYTES_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_route_ids_set, reserved), .count = 4},
};

static const ev_field editorial_image_base_set_fields[] = {
    {.name = "base_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(editorial_image_base_set, base_bytes), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_IMAGE_BASE_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_image_base_set, reserved), .count = 6},
};

const ev_entry editorial_rejected_entry = {
    .name = "editorial.rejected", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_rejected),
    .fields = editorial_rejected_fields,
    .field_count = sizeof editorial_rejected_fields / sizeof editorial_rejected_fields[0]};

const ev_entry editorial_route_ids_set_entry = {
    .name = "editorial.route_ids_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_route_ids_set),
    .fields = editorial_route_ids_set_fields, .field_count = sizeof editorial_route_ids_set_fields / sizeof editorial_route_ids_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EDITORIAL_ROUTE_IDS_TAIL_MAX};

const ev_entry editorial_image_base_set_entry = {
    .name = "editorial.image_base_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_image_base_set),
    .fields = editorial_image_base_set_fields, .field_count = sizeof editorial_image_base_set_fields / sizeof editorial_image_base_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EDITORIAL_IMAGE_BASE_MAX};

static const ev_field editorial_route_story_set_fields[] = {
    {.name = "route_id", .scalar = EV_U16, .offset = offsetof(editorial_route_story_set, route_id),
     .count = 1, .bounded = true, .low = 0, .high = EDITORIAL_ROUTES_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_route_story_set, channel),
     .count = 1, .bounded = true, .low = 1, .high = EDITORIAL_CHANNELS_MAX},
    {.name = "story", .scalar = EV_U8, .offset = offsetof(editorial_route_story_set, story),
     .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_route_story_set, reserved), .count = 4},
};

const ev_entry editorial_route_story_set_entry = {
    .name = "editorial.route_story_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_route_story_set),
    .fields = editorial_route_story_set_fields,
    .field_count = sizeof editorial_route_story_set_fields / sizeof editorial_route_story_set_fields[0]};

static const ev_field editorial_channel_account_fields[] = {
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_channel_account, channel),
     .count = 1, .bounded = true, .low = 1, .high = EDITORIAL_CHANNELS_MAX},
    {.name = "account", .scalar = EV_U8, .offset = offsetof(editorial_channel_account, account),
     .count = 1, .bounded = true, .low = EDITORIAL_ACCOUNT_TEST, .high = EDITORIAL_ACCOUNT_LIVE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_channel_account, reserved), .count = 6},
};

const ev_entry editorial_channel_account_entry = {
    .name = "editorial.channel_account", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_channel_account),
    .fields = editorial_channel_account_fields,
    .field_count = sizeof editorial_channel_account_fields / sizeof editorial_channel_account_fields[0]};
