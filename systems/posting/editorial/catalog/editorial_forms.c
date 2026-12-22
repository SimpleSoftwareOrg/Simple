#include "systems/posting/editorial/catalog/editorial_catalog.h"

static const ev_field editorial_route_form_set_fields[] = {
    {.name = "route_id", .scalar = EV_U16, .offset = offsetof(editorial_route_form_set, route_id), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_ROUTES_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_route_form_set, channel), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_CHANNELS_MAX},
    {.name = "parts", .scalar = EV_U8, .offset = offsetof(editorial_route_form_set, parts), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_FORM_PARTS_ALL},
    {.name = "date_style", .scalar = EV_U8, .offset = offsetof(editorial_route_form_set, date_style), .count = 1,
     .bounded = true, .low = EDITORIAL_FORM_DATE_SHORT, .high = EDITORIAL_FORM_DATE_LONG},
    {.name = "image_max", .scalar = EV_U8, .offset = offsetof(editorial_route_form_set, image_max), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_FORM_IMAGES_MAX},
    {.name = "variant_count", .scalar = EV_U8, .offset = offsetof(editorial_route_form_set, variant_count),
     .count = 1, .bounded = true, .low = 0, .high = EDITORIAL_FORM_VARIANTS_MAX},
    {.name = "enabled", .scalar = EV_U8, .offset = offsetof(editorial_route_form_set, enabled), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "lang_two", .scalar = EV_CHAR, .offset = offsetof(editorial_route_form_set, lang_two),
     .count = EDITORIAL_LANG_BYTES},
    {.name = "text_max_chars", .scalar = EV_U16, .offset = offsetof(editorial_route_form_set, text_max_chars),
     .count = 1, .bounded = true, .low = 0, .high = EDITORIAL_FORM_TEXT_MAX_CHARS},
    {.name = "variants", .scalar = EV_CHAR, .offset = offsetof(editorial_route_form_set, variants),
     .count = EDITORIAL_FORM_VARIANTS_BYTES},
};

static const ev_field editorial_image_form_set_fields[] = {
    {.name = "prefix_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(editorial_image_form_set, prefix_bytes), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_IMAGE_PREFIX_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_image_form_set, channel), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_image_form_set, reserved), .count = 5},
};

static const ev_field editorial_post_images_set_fields[] = {
    {.name = "event_id", .scalar = EV_U8, .offset = offsetof(editorial_post_images_set, event_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "count", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(editorial_post_images_set, count),
     .count = 1, .bounded = true, .low = 0, .high = EDITORIAL_POST_IMAGES_MAX},
    {.name = "cut", .scalar = EV_U8, .offset = offsetof(editorial_post_images_set, cut), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_post_images_set, reserved), .count = 6},
};

static const ev_field editorial_post_image_row_fields[] = {
    {.name = "order", .scalar = EV_U16, .offset = offsetof(editorial_post_image_row, order), .count = 1},
    {.name = "var_len", .scalar = EV_U8, .offset = offsetof(editorial_post_image_row, var_len), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_FORM_VARIANT_BYTES},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_post_image_row, reserved), .count = 1},
    {.name = "url_len", .scalar = EV_U16, .offset = offsetof(editorial_post_image_row, url_len), .count = 1,
     .bounded = true, .low = EDITORIAL_POST_IMAGE_URL_MIN, .high = EDITORIAL_POST_IMAGE_URL_MAX},
    {.name = "pad", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_post_image_row, pad), .count = 2},
    {.name = "variant", .scalar = EV_CHAR, .offset = offsetof(editorial_post_image_row, variant),
     .count = EDITORIAL_FORM_VARIANT_BYTES},
    {.name = "url", .scalar = EV_CHAR, .offset = offsetof(editorial_post_image_row, url),
     .count = EDITORIAL_POST_IMAGE_URL_MAX},
};

const ev_entry editorial_route_form_set_entry = {
    .name = "editorial.route_form_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_route_form_set),
    .fields = editorial_route_form_set_fields,
    .field_count = sizeof editorial_route_form_set_fields / sizeof editorial_route_form_set_fields[0]};

const ev_entry editorial_image_form_set_entry = {
    .name = "editorial.image_form_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_image_form_set),
    .fields = editorial_image_form_set_fields,
    .field_count = sizeof editorial_image_form_set_fields / sizeof editorial_image_form_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EDITORIAL_IMAGE_PREFIX_MAX};

const ev_entry editorial_post_images_set_entry = {
    .name = "editorial.post_images_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_post_images_set),
    .fields = editorial_post_images_set_fields,
    .field_count = sizeof editorial_post_images_set_fields / sizeof editorial_post_images_set_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = EDITORIAL_POST_IMAGES_TAIL_MAX,
    .tail_record_bytes = sizeof(editorial_post_image_row), .tail_fields = editorial_post_image_row_fields,
    .tail_field_count = sizeof editorial_post_image_row_fields / sizeof editorial_post_image_row_fields[0]};
