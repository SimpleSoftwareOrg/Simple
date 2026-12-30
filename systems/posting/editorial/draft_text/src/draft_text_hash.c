#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/draft_text/draft_text.h"

enum {
    DRAFT_TEXT_CORE_START_AT = EDITORIAL_ID_BYTES,
    DRAFT_TEXT_CORE_END_AT = DRAFT_TEXT_CORE_START_AT + sizeof(int64_t),
    DRAFT_TEXT_CORE_BRAND_AT = DRAFT_TEXT_CORE_END_AT + sizeof(int64_t),
    DRAFT_TEXT_CORE_EXTRA_BRANDS_AT,
    DRAFT_TEXT_CORE_STATUS_AT,
    DRAFT_TEXT_CORE_KIND_AT,
    DRAFT_TEXT_CORE_FLAGS_AT,
    DRAFT_TEXT_CORE_BYTES
};

static uint16_t draft_text_image_order(const draft_text_input *input, uint8_t index) {
    draft_text_image image;
    input->image_of(input->context, index, &image);
    return image.order;
}

static bool draft_text_image_before(const draft_text_input *input, uint8_t left, uint8_t right) {
    uint16_t left_order = draft_text_image_order(input, left);
    uint16_t right_order = draft_text_image_order(input, right);
    if (left_order != right_order) return left_order < right_order;
    return left < right;
}

static void draft_text_sort_image_order(const draft_text_input *input,
                                        uint8_t ordered[DRAFT_TEXT_IMAGES_MAX], uint8_t *count) {
    uint8_t total = input->has_images != 0 ? input->image_count : 0;
    if (total > DRAFT_TEXT_IMAGES_MAX) total = DRAFT_TEXT_IMAGES_MAX;
    for (uint8_t index = 0; index < total; index++) ordered[index] = index;
    for (uint8_t outer = 1; outer < total; outer++) {
        uint8_t item = ordered[outer];
        uint8_t inner = outer;
        while (inner > 0 && draft_text_image_before(input, item, ordered[inner - 1u])) {
            ordered[inner] = ordered[inner - 1u];
            inner -= 1u;
        }
        ordered[inner] = item;
    }
    *count = total;
}

uint8_t draft_text_select_images(const draft_text_input *input, char out[EDITORIAL_IMAGES_BYTES],
                                 uint8_t ordered[DRAFT_TEXT_IMAGES_MAX]) {
    draft_text_image image;
    uint8_t total = 0;
    uint8_t picked = 0;
    if (out != NULL) memset(out, 0, EDITORIAL_IMAGES_BYTES);
    if (input == NULL || out == NULL || ordered == NULL || input->image_of == NULL) return 0;
    draft_text_sort_image_order(input, ordered, &total);
    for (uint8_t index = 0; index < total && picked < EDITORIAL_IMAGES_MAX; index++) {
        input->image_of(input->context, ordered[index], &image);
        if (!drafting_valid_variant(image.variant.bytes, image.variant.len)) continue;
        memcpy(out + (size_t)picked * EDITORIAL_IMAGE_NAME_BYTES, image.variant.bytes, image.variant.len);
        picked += 1u;
    }
    return picked;
}

static bool draft_text_chain_digest(uint8_t acc[SHA256_BYTES], const uint8_t item[SHA256_BYTES]) {
    uint8_t pair[SHA256_BYTES * 2u];
    memcpy(pair, acc, SHA256_BYTES);
    memcpy(pair + SHA256_BYTES, item, SHA256_BYTES);
    return sha256_of(pair, sizeof pair, acc);
}

static bool draft_text_hash_text_into(uint8_t acc[SHA256_BYTES], const char *bytes, size_t len, size_t cap) {
    uint8_t part[SHA256_BYTES];
    size_t safe = len <= cap ? len : cap;
    if (safe > 0 && bytes == NULL) return false;
    return sha256_of(safe > 0 ? bytes : "", safe, part) && draft_text_chain_digest(acc, part);
}

static bool draft_text_hash_core_into(uint8_t acc[SHA256_BYTES], const draft_text_input *input) {
    uint8_t buf[DRAFT_TEXT_CORE_BYTES];
    uint8_t part[SHA256_BYTES];
    memset(buf, 0, sizeof buf);
    memcpy(buf, input->event_id, EDITORIAL_ID_BYTES);
    if (input->has_core != 0) {
        memcpy(buf + DRAFT_TEXT_CORE_START_AT, &input->start_utc, sizeof input->start_utc);
        memcpy(buf + DRAFT_TEXT_CORE_END_AT, &input->end_utc, sizeof input->end_utc);
        buf[DRAFT_TEXT_CORE_BRAND_AT] = input->brand;
        buf[DRAFT_TEXT_CORE_EXTRA_BRANDS_AT] = input->extra_brands;
        buf[DRAFT_TEXT_CORE_STATUS_AT] = input->status;
        buf[DRAFT_TEXT_CORE_KIND_AT] = input->kind;
        buf[DRAFT_TEXT_CORE_FLAGS_AT] = input->flags;
    }
    return sha256_of(buf, sizeof buf, part) && draft_text_chain_digest(acc, part);
}

static bool draft_text_hash_tickets_into(uint8_t acc[SHA256_BYTES], const draft_text_input *input) {
    draft_text_ticket ticket;
    uint8_t count = input->has_tickets != 0 ? input->ticket_count : 0;
    uint8_t header[2] = {count, input->has_tickets != 0 ? input->ticket_cut : 0};
    uint8_t part[SHA256_BYTES];
    uint8_t item[SHA256_BYTES];
    if (count > DRAFT_TEXT_TICKETS_MAX) count = DRAFT_TEXT_TICKETS_MAX;
    if (!sha256_of(header, sizeof header, part)) return false;
    for (uint8_t index = 0; index < count; index++) {
        input->ticket_of(input->context, index, &ticket);
        if (!sha256_of(ticket.row, input->ticket_row_bytes, item)) return false;
        if (!draft_text_chain_digest(part, item)) return false;
    }
    return draft_text_chain_digest(acc, part);
}

static bool draft_text_hash_images_into(uint8_t acc[SHA256_BYTES], const draft_text_input *input) {
    draft_text_image image;
    uint8_t ordered[DRAFT_TEXT_IMAGES_MAX];
    uint8_t count = 0;
    uint8_t header[2] = {0, input->has_images != 0 ? input->images_cut : 0};
    uint8_t part[SHA256_BYTES];
    uint8_t item[SHA256_BYTES];
    draft_text_sort_image_order(input, ordered, &count);
    header[0] = count;
    if (!sha256_of(header, sizeof header, part)) return false;
    for (uint8_t index = 0; index < count; index++) {
        input->image_of(input->context, ordered[index], &image);
        if (!sha256_of(image.row, input->image_row_bytes, item)) return false;
        if (!draft_text_chain_digest(part, item)) return false;
    }
    return draft_text_chain_digest(acc, part);
}

static bool draft_text_hash_en_content(uint8_t acc[SHA256_BYTES], const draft_text_input *input) {
    if (input->has_content == 0) {
        return draft_text_hash_text_into(acc, "", 0, 0) && draft_text_hash_text_into(acc, "", 0, 0) &&
               draft_text_hash_text_into(acc, "", 0, 0) && draft_text_hash_text_into(acc, "", 0, 0);
    }
    return draft_text_hash_text_into(acc, input->djs.bytes, input->djs.len, input->djs.cap) &&
           draft_text_hash_text_into(acc, input->description_en.bytes, input->description_en.len,
                                     input->description_en.cap) &&
           draft_text_hash_text_into(acc, input->short_description_en.bytes, input->short_description_en.len,
                                     input->short_description_en.cap) &&
           draft_text_hash_text_into(acc, input->dress_code.bytes, input->dress_code.len, input->dress_code.cap);
}

static bool draft_text_hash_bg_content(uint8_t acc[SHA256_BYTES], const draft_text_input *input) {
    if (input->has_content == 0) {
        return draft_text_hash_text_into(acc, "", 0, 0) && draft_text_hash_text_into(acc, "", 0, 0) &&
               draft_text_hash_text_into(acc, "", 0, 0) && draft_text_hash_text_into(acc, "", 0, 0);
    }
    return draft_text_hash_text_into(acc, input->djs.bytes, input->djs.len, input->djs.cap) &&
           draft_text_hash_text_into(acc, input->description_bg.bytes, input->description_bg.len,
                                     input->description_bg.cap) &&
           draft_text_hash_text_into(acc, input->short_description_bg.bytes, input->short_description_bg.len,
                                     input->short_description_bg.cap) &&
           draft_text_hash_text_into(acc, input->dress_code_bg.bytes, input->dress_code_bg.len,
                                     input->dress_code_bg.cap);
}

static bool draft_text_hash_head_and_meta(uint8_t acc[SHA256_BYTES], const draft_text_input *input,
                                          const char lang[EDITORIAL_LANG_BYTES]) {
    uint16_t cut_mask = input->cut_mask;
    uint8_t tail[sizeof cut_mask + EDITORIAL_LANG_BYTES];
    memcpy(tail, &cut_mask, sizeof cut_mask);
    memcpy(tail + sizeof cut_mask, lang, EDITORIAL_LANG_BYTES);
    return sha256_of(tail, sizeof tail, acc) && draft_text_hash_core_into(acc, input) &&
           draft_text_hash_text_into(acc, input->name.bytes, input->name.len, input->name.cap) &&
           draft_text_hash_text_into(acc, input->slug.bytes, input->slug.len, input->slug.cap);
}

static bool draft_text_source_args_valid(const draft_text_input *input, const char lang[EDITORIAL_LANG_BYTES],
                                         const uint8_t *out) {
    if (input == NULL || lang == NULL || out == NULL) return false;
    return drafting_valid_lang(lang) && input->ticket_of != NULL && input->image_of != NULL;
}

bool draft_text_source_hash(const draft_text_input *input, const char lang[EDITORIAL_LANG_BYTES],
                            uint8_t out[EDITORIAL_HASH_BYTES]) {
    uint8_t acc[SHA256_BYTES];
    bool content_ok;
    if (!draft_text_source_args_valid(input, lang, out)) return false;
    if (!draft_text_hash_head_and_meta(acc, input, lang)) return false;
    content_ok = drafting_is_bg(lang) ? draft_text_hash_bg_content(acc, input)
                                      : draft_text_hash_en_content(acc, input);
    if (!content_ok || !draft_text_hash_tickets_into(acc, input) ||
        !draft_text_hash_images_into(acc, input)) return false;
    memcpy(out, acc, EDITORIAL_HASH_BYTES);
    return true;
}
