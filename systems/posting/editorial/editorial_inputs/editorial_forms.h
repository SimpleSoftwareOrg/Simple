#ifndef SYSTEMS_POSTING_EDITORIAL_EDITORIAL_INPUTS_EDITORIAL_FORMS_H
#define SYSTEMS_POSTING_EDITORIAL_EDITORIAL_INPUTS_EDITORIAL_FORMS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/editorial/editorial_inputs/editorial_inputs.h"

enum {
    EDITORIAL_ROUTE_FORM_SET = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 67,
    EDITORIAL_IMAGE_FORM_SET = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 68,
    EDITORIAL_POST_IMAGES_SET = EDITORIAL_SCOPE * EV_SCOPE_KINDS + 69
};

enum {
    EDITORIAL_FORM_PART_TITLE = 1,
    EDITORIAL_FORM_PART_DATE = 2,
    EDITORIAL_FORM_PART_SHORT = 4,
    EDITORIAL_FORM_PART_FULL = 8,
    EDITORIAL_FORM_PART_LINEUP = 16,
    EDITORIAL_FORM_PART_DRESS = 32,
    EDITORIAL_FORM_PART_PRICES = 64,
    EDITORIAL_FORM_PARTS_ALL = 127
};

enum {
    EDITORIAL_FORM_DATE_SHORT = 0,
    EDITORIAL_FORM_DATE_LONG = 1
};

enum {
    EDITORIAL_FORM_ROUTES_MAX = 64,
    EDITORIAL_FORM_CHANNELS_MAX = 16,
    EDITORIAL_FORM_IMAGES_MAX = 4,
    EDITORIAL_FORM_VARIANTS_MAX = 4,
    EDITORIAL_FORM_VARIANT_BYTES = 32,
    EDITORIAL_FORM_VARIANTS_BYTES = 128,
    EDITORIAL_FORM_TEXT_MAX_CHARS = 8192,
    EDITORIAL_IMAGE_PREFIX_MAX = 160
};

enum {
    EDITORIAL_POST_IMAGES_MAX = 4,
    EDITORIAL_POST_IMAGE_URL_MIN = 9,
    EDITORIAL_POST_IMAGE_URL_MAX = 256,
    EDITORIAL_POST_IMAGES_TAIL_MAX = 4736
};

enum {
    EDITORIAL_ROUTE_FORM_SET_BYTES = 140,
    EDITORIAL_IMAGE_FORM_SET_BYTES = 8,
    EDITORIAL_POST_IMAGES_SET_BYTES = 24,
    EDITORIAL_POST_IMAGE_ROW_BYTES = 296
};

typedef struct editorial_route_form_set {
    uint16_t route_id;
    uint8_t channel;
    uint8_t parts;
    uint8_t date_style;
    uint8_t image_max;
    uint8_t variant_count;
    uint8_t enabled;
    char lang_two[EDITORIAL_LANG_BYTES];
    uint16_t text_max_chars;
    char variants[EDITORIAL_FORM_VARIANTS_BYTES];
} editorial_route_form_set;

typedef struct editorial_image_form_set {
    uint16_t prefix_bytes;
    uint8_t channel;
    uint8_t reserved[5];
} editorial_image_form_set;

typedef struct editorial_post_images_set {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    uint8_t count;
    uint8_t cut;
    uint8_t reserved[6];
} editorial_post_images_set;

typedef struct editorial_post_image_row {
    uint16_t order;
    uint8_t var_len;
    uint8_t reserved;
    uint16_t url_len;
    uint8_t pad[2];
    char variant[EDITORIAL_FORM_VARIANT_BYTES];
    char url[EDITORIAL_POST_IMAGE_URL_MAX];
} editorial_post_image_row;

__attribute__((warn_unused_result)) bool editorial_route_form_valid(const editorial_route_form_set *form);
__attribute__((warn_unused_result)) bool editorial_image_prefix_valid(const char *prefix, size_t length);
__attribute__((warn_unused_result)) bool editorial_image_prefix_settable(const char *prefix, size_t length);

_Static_assert(sizeof(editorial_route_form_set) == EDITORIAL_ROUTE_FORM_SET_BYTES,
               "editorial.route_form_set is 140 bytes");
_Static_assert(sizeof(editorial_image_form_set) == EDITORIAL_IMAGE_FORM_SET_BYTES,
               "editorial.image_form_set is 8 bytes");
_Static_assert(sizeof(editorial_post_images_set) == EDITORIAL_POST_IMAGES_SET_BYTES,
               "editorial.post_images_set is 24 bytes");
_Static_assert(sizeof(editorial_post_image_row) == EDITORIAL_POST_IMAGE_ROW_BYTES,
               "an editorial.post_images_set row is 296 bytes");

#endif
