#ifndef SYSTEMS_POSTING_EDITORIAL_DRAFT_TEXT_DRAFT_TEXT_H
#define SYSTEMS_POSTING_EDITORIAL_DRAFT_TEXT_DRAFT_TEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"

enum {
    DRAFT_TEXT_SUFFIX_MAX = 256,
    DRAFT_TEXT_TICKETS_MAX = 16,
    DRAFT_TEXT_IMAGES_MAX = 16
};

typedef struct draft_text_slice {
    const char *bytes;
    size_t len;
    size_t cap;
} draft_text_slice;

typedef struct draft_text_ticket {
    draft_text_slice name_en;
    draft_text_slice name_bg;
    const void *row;
    int64_t price;
    uint8_t per_couple;
} draft_text_ticket;

typedef struct draft_text_image {
    draft_text_slice variant;
    const void *row;
    uint16_t order;
} draft_text_image;

typedef struct draft_text_input {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    uint8_t has_core;
    int64_t start_utc;
    int64_t end_utc;
    uint8_t brand;
    uint8_t extra_brands;
    uint8_t status;
    uint8_t kind;
    uint8_t flags;
    uint8_t has_content;
    uint8_t has_tickets;
    uint8_t has_images;
    uint8_t ticket_count;
    uint8_t ticket_cut;
    uint8_t image_count;
    uint8_t images_cut;
    uint16_t cut_mask;
    size_t dj_name_cap;
    size_t ticket_row_bytes;
    size_t image_row_bytes;
    draft_text_slice name;
    draft_text_slice slug;
    draft_text_slice djs;
    draft_text_slice description_en;
    draft_text_slice description_bg;
    draft_text_slice short_description_en;
    draft_text_slice short_description_bg;
    draft_text_slice dress_code;
    draft_text_slice dress_code_bg;
    const void *context;
    void (*ticket_of)(const void *context, uint8_t index, draft_text_ticket *out);
    void (*image_of)(const void *context, uint8_t index, draft_text_image *out);
} draft_text_input;

__attribute__((warn_unused_result)) uint8_t drafting_u8_of(uint32_t value);
__attribute__((warn_unused_result)) uint16_t drafting_u16_of(uint32_t value);
__attribute__((warn_unused_result)) uint32_t drafting_u32_from_size(size_t value);
__attribute__((warn_unused_result)) int64_t drafting_time_us_to_utc(int64_t time_us);
__attribute__((warn_unused_result)) bool drafting_is_zero(const void *bytes, size_t len);
__attribute__((warn_unused_result)) bool drafting_valid_lang(const char lang[EDITORIAL_LANG_BYTES]);
__attribute__((warn_unused_result)) bool drafting_is_bg(const char lang[EDITORIAL_LANG_BYTES]);
__attribute__((warn_unused_result)) bool drafting_valid_variant(const char *variant, size_t len);
__attribute__((warn_unused_result)) bool drafting_valid_tail(uint32_t expected, ev_bytes tail);
__attribute__((warn_unused_result)) uint16_t draft_text_assemble(const draft_text_input *input, const char lang[EDITORIAL_LANG_BYTES],
                                                                 char out[EDITORIAL_TEXT_MAX], char suffix[DRAFT_TEXT_SUFFIX_MAX]);
__attribute__((warn_unused_result)) bool draft_text_source_hash(const draft_text_input *input, const char lang[EDITORIAL_LANG_BYTES],
                                                                uint8_t out[EDITORIAL_HASH_BYTES]);
__attribute__((warn_unused_result)) uint8_t draft_text_select_images(const draft_text_input *input, char out[EDITORIAL_IMAGES_BYTES],
                                                                     uint8_t ordered[DRAFT_TEXT_IMAGES_MAX]);

#endif
