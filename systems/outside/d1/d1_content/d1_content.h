#ifndef SYSTEMS_OUTSIDE_D1_D1_CONTENT_D1_CONTENT_H
#define SYSTEMS_OUTSIDE_D1_D1_CONTENT_D1_CONTENT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/jpull/jpull.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/outside/d1/catalog/d1_catalog.h"
#include "systems/outside/d1/d1_text/d1_text.h"

enum {
    D1_CONTENT_DJS_MAX = 1024,
    D1_CONTENT_DJ_NAME_MAX = 64,
    D1_CONTENT_DJS_COUNT_MAX = 16,
    D1_CONTENT_DESCRIPTION_EN_MAX = 4096,
    D1_CONTENT_DESCRIPTION_BG_MAX = 8192,
    D1_CONTENT_SHORT_DESCRIPTION_EN_MAX = 512,
    D1_CONTENT_SHORT_DESCRIPTION_BG_MAX = 1024,
    D1_CONTENT_DRESS_CODE_MAX = 256,
    D1_CONTENT_DRESS_CODE_BG_MAX = 512,
    D1_CONTENT_TAIL_MAX = 15616,
    D1_CONTENT_TICKETS_MAX = 16,
    D1_CONTENT_TICKET_NAME_EN_MAX = 64,
    D1_CONTENT_TICKET_NAME_BG_MAX = 128,
    D1_CONTENT_TICKET_ROW_BYTES = 208,
    D1_CONTENT_TICKETS_TAIL_MAX = 3328,
    D1_CONTENT_IMAGES_MAX = 16,
    D1_CONTENT_IMAGE_VARIANT_MAX = 32,
    D1_CONTENT_IMAGE_URL_MAX = 256,
    D1_CONTENT_IMAGE_ROW_BYTES = 296,
    D1_CONTENT_IMAGES_TAIL_MAX = 4736
};

enum {
    D1_CONTENT_TEXT_DJS = 0,
    D1_CONTENT_TEXT_DESC_EN = 1,
    D1_CONTENT_TEXT_DESC_BG = 2,
    D1_CONTENT_TEXT_SHORT_EN = 3,
    D1_CONTENT_TEXT_SHORT_BG = 4,
    D1_CONTENT_TEXT_DRESS = 5,
    D1_CONTENT_TEXT_DRESS_BG = 6,
    D1_CONTENT_TEXTS = 7
};

enum {
    D1_CONTENT_COL_ID = 0,
    D1_CONTENT_COL_DJS = 1,
    D1_CONTENT_COL_DESC_EN = 2,
    D1_CONTENT_COL_DESC_BG = 3,
    D1_CONTENT_COL_SHORT_EN = 4,
    D1_CONTENT_COL_SHORT_BG = 5,
    D1_CONTENT_COL_DRESS = 6,
    D1_CONTENT_COL_DRESS_BG = 7,
    D1_CONTENT_COL_TICKETS = 8,
    D1_CONTENT_COL_IMAGES = 9,
    D1_CONTENT_COLS = 10,
    D1_CONTENT_COL_NONE = D1_CONTENT_COLS
};

enum {
    D1_CONTENT_IMAGE_BASE_MIN = 9,
    D1_CONTENT_IMAGE_BASE_RESERVED = 6,
    D1_CONTENT_BASE_BYTES = 264,
    D1_CONTENT_INNER_TOKEN_BYTES = 4096
};

typedef struct d1_content_texts_put {
    uint8_t event_id[D1_ID_BYTES];
    uint16_t djs_bytes;
    uint16_t description_en_bytes;
    uint16_t description_bg_bytes;
    uint16_t short_description_en_bytes;
    uint16_t short_description_bg_bytes;
    uint16_t dress_code_bytes;
    uint16_t dress_code_bg_bytes;
    uint16_t cut_fields;
    uint8_t reserved[8];
} d1_content_texts_put;

typedef struct d1_content_tickets_put {
    uint8_t event_id[D1_ID_BYTES];
    uint8_t count;
    uint8_t cut;
    uint8_t reserved[6];
} d1_content_tickets_put;

typedef struct d1_content_ticket_row {
    int64_t price;
    uint8_t per_couple;
    uint8_t en_len;
    uint8_t bg_len;
    uint8_t reserved[5];
    char name_en[D1_CONTENT_TICKET_NAME_EN_MAX];
    char name_bg[D1_CONTENT_TICKET_NAME_BG_MAX];
} d1_content_ticket_row;

typedef struct d1_content_images_put {
    uint8_t event_id[D1_ID_BYTES];
    uint8_t count;
    uint8_t cut;
    uint8_t reserved[6];
} d1_content_images_put;

typedef struct d1_content_image_row {
    uint16_t order;
    uint8_t var_len;
    uint8_t reserved;
    uint16_t url_len;
    uint8_t pad[2];
    char variant[D1_CONTENT_IMAGE_VARIANT_MAX];
    char url[D1_CONTENT_IMAGE_URL_MAX];
} d1_content_image_row;

typedef struct d1_ticket_draft {
    d1_content_ticket_row row;
    char fallback_room[D1_CONTENT_TICKET_NAME_BG_MAX + 1u];
    uint8_t fallback_len;
    bool has_price;
    bool has_name_en;
    bool has_order;
    bool bad;
    bool cut;
    int64_t order;
    uint8_t member;
} d1_ticket_draft;

typedef struct d1_image_draft {
    d1_content_image_row row;
    bool has_path;
    bool has_variant;
    bool has_order;
    bool bad;
    uint16_t index;
    uint8_t member;
    char path_room[D1_CONTENT_IMAGE_URL_MAX];
    uint16_t path_len;
} d1_image_draft;

typedef struct d1_content_base {
    uint16_t url_len;
    uint8_t reserved[D1_CONTENT_IMAGE_BASE_RESERVED];
    char url[D1_CONTENT_IMAGE_URL_MAX];
} d1_content_base;

typedef struct d1_content {
    uint32_t seen;
    uint32_t bad;
    uint8_t ident[D1_ID_BYTES];
    uint16_t text_len[D1_CONTENT_TEXTS];
    uint16_t cut_fields;
    uint8_t ticket_count;
    uint8_t ticket_cut;
    uint8_t image_count;
    uint8_t image_cut;
    uint8_t has_base;
    uint8_t reserved[3];
    int64_t ticket_order[D1_CONTENT_TICKETS_MAX];
    uint8_t ticket_has_order[D1_CONTENT_TICKETS_MAX];
    char text[D1_CONTENT_TAIL_MAX];
    d1_content_ticket_row tickets[D1_CONTENT_TICKETS_MAX];
    d1_content_image_row images[D1_CONTENT_IMAGES_MAX];
    jpull_t inner;
    char inner_token[D1_CONTENT_INNER_TOKEN_BYTES];
    d1_ticket_draft ticket_draft;
    d1_image_draft image_draft;
} d1_content;

_Static_assert(sizeof(d1_content_base) == D1_CONTENT_BASE_BYTES, "image base is 264 bytes");
_Static_assert(sizeof(d1_content_ticket_row) == D1_CONTENT_TICKET_ROW_BYTES, "ticket row is 208 bytes");
_Static_assert(sizeof(d1_content_image_row) == D1_CONTENT_IMAGE_ROW_BYTES, "image row is 296 bytes");
_Static_assert(D1_TEXT_ID_BYTES == D1_ID_BYTES, "content id matches d1 id");

__attribute__((warn_unused_result)) bool d1_content_base_ok(const char *url, size_t length);
void d1_content_base_from(const d1_image_base_set *event, ev_bytes tail, d1_content_base *base);
void d1_content_start(d1_content *content, const d1_content_base *base);
__attribute__((warn_unused_result)) uint8_t d1_content_key(d1_content *content, core_str_t name);
void d1_content_value(d1_content *content, const d1_content_base *base, uint8_t column, const jpull_tok_t *tok);
__attribute__((warn_unused_result)) bool d1_content_row_ok(const d1_content *content);
void d1_content_finish(d1_content *content);
__attribute__((warn_unused_result)) uint32_t d1_content_pack_texts(const d1_content *content, d1_content_texts_put *put,
                                                                   char tail[D1_CONTENT_TAIL_MAX]);
__attribute__((warn_unused_result)) uint32_t d1_content_pack_tickets(const d1_content *content, d1_content_tickets_put *put,
                                                                     char tail[D1_CONTENT_TICKETS_TAIL_MAX]);
__attribute__((warn_unused_result)) uint32_t d1_content_pack_images(const d1_content *content, d1_content_images_put *put,
                                                                    char tail[D1_CONTENT_IMAGES_TAIL_MAX]);

#endif
