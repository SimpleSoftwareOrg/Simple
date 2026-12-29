#ifndef LIB_FMT_POST_POST_H
#define LIB_FMT_POST_POST_H

#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    POST_NAME_MAX = 56,
    POST_DJS_MAX = 16,
    POST_DJ_BYTES_MAX = 64,
    POST_DJS_BYTES_MAX = 1024,
    POST_DESC_EN_MAX = 4096,
    POST_DESC_BG_MAX = 8192,
    POST_SHORT_EN_MAX = 512,
    POST_SHORT_BG_MAX = 1024,
    POST_DRESS_EN_MAX = 256,
    POST_DRESS_BG_MAX = 512,
    POST_TICKETS_MAX = 16,
    POST_TICKET_NAME_EN_MAX = 64,
    POST_TICKET_NAME_BG_MAX = 128,
    POST_IMAGES_MAX = 16,
    POST_VARIANT_MAX = 32,
    POST_URL_MAX = 256,
    POST_ACCEPTED_VARIANTS_MAX = 16,
    POST_TEXT_OUTPUT_MAX = 8192,
    POST_YEAR_MIN = 1970,
    POST_YEAR_MAX = 2199
};

enum {
    POST_CUT_DJS = 1 << 0,
    POST_CUT_DESC_EN = 1 << 1,
    POST_CUT_DESC_BG = 1 << 2,
    POST_CUT_SHORT_EN = 1 << 3,
    POST_CUT_SHORT_BG = 1 << 4,
    POST_CUT_DRESS_EN = 1 << 5,
    POST_CUT_DRESS_BG = 1 << 6,
    POST_CUT_TICKETS = 1 << 7,
    POST_CUT_IMAGES = 1 << 8,
    POST_CUT_KNOWN_MASK = 0x01FF
};

enum {
    POST_PART_NAME = 1 << 0,
    POST_PART_DATE = 1 << 1,
    POST_PART_SHORT = 1 << 2,
    POST_PART_DJS = 1 << 3,
    POST_PART_DRESS = 1 << 4,
    POST_PART_PRICES = 1 << 5
};

enum {
    POST_LANG_EN = 1,
    POST_LANG_BG = 2
};

typedef enum post_status {
    POST_OK = 0,
    POST_UNAPPROVABLE = 1,
    POST_ERR_ARG = 2,
    POST_ERR_BOUND = 3,
    POST_ERR_UTF8 = 4,
    POST_ERR_DATE = 5,
    POST_ERR_IMAGE = 6,
    POST_ERR_SPACE = 7
} post_status;

typedef enum post_reason {
    POST_REASON_NONE = 0,
    POST_REASON_CUT_FIELD = 1,
    POST_REASON_MISSING_VARIANT = 2
} post_reason;

typedef struct post_local_date {
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t weekday;
    uint8_t reserved;
} post_local_date;

typedef struct post_ticket_row {
    int64_t price;
    uint8_t per_couple;
    uint8_t name_en_len;
    uint8_t name_bg_len;
    uint8_t reserved[5];
    char name_en[POST_TICKET_NAME_EN_MAX];
    char name_bg[POST_TICKET_NAME_BG_MAX];
} post_ticket_row;

typedef struct post_image_row {
    uint16_t order;
    uint8_t variant_len;
    uint8_t reserved;
    uint16_t url_len;
    uint8_t pad[2];
    char variant[POST_VARIANT_MAX];
    char url[POST_URL_MAX];
} post_image_row;

typedef struct post_event {
    core_str_t name;
    post_local_date start_local;
    core_str_t djs;
    core_str_t description_en;
    core_str_t description_bg;
    core_str_t short_description_en;
    core_str_t short_description_bg;
    core_str_t dress_code;
    core_str_t dress_code_bg;
    const post_ticket_row *tickets;
    uint8_t ticket_count;
    uint8_t image_count;
    uint16_t cut_mask;
    const post_image_row *images;
} post_event;

typedef struct post_limits {
    uint32_t text_max_bytes;
    uint16_t title_max_bytes;
    uint8_t image_min;
    uint8_t image_max;
    uint8_t show_prices;
    uint8_t language;
    uint8_t accepted_count;
    uint8_t require_variant;
    core_str_t accepted_variants[POST_ACCEPTED_VARIANTS_MAX];
} post_limits;

typedef struct post_text_result {
    post_status status;
    post_reason reason;
    uint16_t cut_fields_used;
    uint16_t dropped_parts;
    uint8_t truncated;
    uint8_t approvable;
    size_t length;
} post_text_result;

typedef struct post_image_choice {
    uint16_t order;
    uint8_t variant_len;
    uint8_t source_index;
    uint16_t url_len;
    uint8_t reserved[2];
    char variant[POST_VARIANT_MAX];
    char url[POST_URL_MAX];
} post_image_choice;

typedef struct post_image_result {
    post_status status;
    post_reason reason;
    uint16_t cut_fields_used;
    uint8_t count;
    uint8_t approvable;
    uint8_t missing_variant;
    uint8_t reserved;
} post_image_result;

_Static_assert(sizeof(post_local_date) == 8, "post_local_date must be 8 bytes");
_Static_assert(sizeof(post_ticket_row) == 208, "post_ticket_row must match calendar_ticket_row");
_Static_assert(offsetof(post_ticket_row, name_en) == 16, "post_ticket_row.name_en at 16");
_Static_assert(offsetof(post_ticket_row, name_bg) == 80, "post_ticket_row.name_bg at 80");
_Static_assert(sizeof(post_image_row) == 296, "post_image_row must match calendar_image_row");
_Static_assert(offsetof(post_image_row, variant) == 8, "post_image_row.variant at 8");
_Static_assert(offsetof(post_image_row, url) == 40, "post_image_row.url at 40");
_Static_assert(sizeof(post_image_choice) == 296, "post_image_choice must be 296 bytes");

__attribute__((warn_unused_result)) post_text_result post_format_text(const post_event *event, const post_limits *limits, char *out, size_t cap);

__attribute__((warn_unused_result)) post_text_result post_format_title(const post_event *event, const post_limits *limits, char *out, size_t cap);

__attribute__((warn_unused_result)) post_image_result post_pick_images(const post_event *event, const post_limits *limits, post_image_choice *out,
                                                                       size_t cap);

#endif
