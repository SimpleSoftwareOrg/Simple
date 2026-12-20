#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "systems/outside/d1/d1_content/d1_content.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static d1_content content;
static char text_tail[D1_CONTENT_TAIL_MAX];
static char ticket_tail[D1_CONTENT_TICKETS_TAIL_MAX];
static char image_tail[D1_CONTENT_IMAGES_TAIL_MAX];

static void require(bool holds) {
    if (!holds) abort();
}

static bool all_zero(const void *bytes, size_t count) {
    const unsigned char *cursor = bytes;
    for (size_t index = 0; index < count; index++) {
        if (cursor[index] != 0u) return false;
    }
    return true;
}

static bool utf8_no_nul(const char *bytes, size_t length) {
    size_t pos = 0;
    while (pos < length) {
        size_t width = json_utf8_seq_len((const unsigned char *)bytes + pos, length - pos);
        if (bytes[pos] == '\0' || width == 0u) return false;
        pos += width;
    }
    return true;
}

static bool djs_valid(const char *bytes, uint16_t length) {
    size_t start = 0;
    uint32_t count = 0;
    if (length == 0u) return true;
    if (length > D1_CONTENT_DJS_MAX || !utf8_no_nul(bytes, length)) return false;
    for (size_t pos = 0; pos <= length; pos++) {
        if (pos < length && bytes[pos] != '\n') continue;
        size_t part = pos - start;
        count++;
        if (part == 0u || part > D1_CONTENT_DJ_NAME_MAX || count > D1_CONTENT_DJS_COUNT_MAX) return false;
        start = pos + 1u;
    }
    return true;
}

static void check_texts(const d1_content_texts_put *put, uint32_t tail_bytes) {
    uint32_t total = (uint32_t)put->djs_bytes + put->description_en_bytes + put->description_bg_bytes +
                     put->short_description_en_bytes + put->short_description_bg_bytes + put->dress_code_bytes +
                     put->dress_code_bg_bytes;
    uint16_t lengths[6] = {put->description_en_bytes, put->description_bg_bytes, put->short_description_en_bytes,
                           put->short_description_bg_bytes, put->dress_code_bytes, put->dress_code_bg_bytes};
    uint32_t pos = put->djs_bytes;
    require(total == tail_bytes && put->cut_fields <= 0x7Fu);
    require(all_zero(put->reserved, sizeof put->reserved));
    require(djs_valid(text_tail, put->djs_bytes));
    for (size_t index = 0; index < 6u; index++) {
        require(utf8_no_nul(text_tail + pos, lengths[index]));
        pos += lengths[index];
    }
}

static void check_tickets(const d1_content_tickets_put *put, uint32_t tail_bytes) {
    require(put->count <= D1_CONTENT_TICKETS_MAX && put->cut <= 1u);
    require(tail_bytes == (uint32_t)put->count * D1_CONTENT_TICKET_ROW_BYTES);
    require(all_zero(put->reserved, sizeof put->reserved));
    for (uint8_t index = 0; index < put->count; index++) {
        d1_content_ticket_row row;
        memcpy(&row, ticket_tail + (size_t)index * sizeof row, sizeof row);
        require(row.price >= 0 && row.per_couple <= 1u);
        require(row.en_len <= D1_CONTENT_TICKET_NAME_EN_MAX && row.bg_len <= D1_CONTENT_TICKET_NAME_BG_MAX);
        require(all_zero(row.reserved, sizeof row.reserved));
        require(all_zero(row.name_en + row.en_len, sizeof row.name_en - row.en_len));
        require(all_zero(row.name_bg + row.bg_len, sizeof row.name_bg - row.bg_len));
        require(utf8_no_nul(row.name_en, row.en_len) && utf8_no_nul(row.name_bg, row.bg_len));
    }
}

static d1_content_base fuzz_base;
static d1_content_image_row fuzz_image_row;

static void check_images(const d1_content_images_put *put, uint32_t tail_bytes) {
    require(put->count <= D1_CONTENT_IMAGES_MAX && put->cut <= 1u);
    require(tail_bytes == (uint32_t)put->count * D1_CONTENT_IMAGE_ROW_BYTES);
    require(all_zero(put->reserved, sizeof put->reserved));
    for (uint8_t index = 0; index < put->count; index++) {
        memcpy(&fuzz_image_row, image_tail + (size_t)index * sizeof fuzz_image_row, sizeof fuzz_image_row);
        require(fuzz_image_row.reserved == 0u && all_zero(fuzz_image_row.pad, sizeof fuzz_image_row.pad));
        require(fuzz_image_row.var_len >= 1u && fuzz_image_row.var_len <= D1_CONTENT_IMAGE_VARIANT_MAX);
        require(d1_content_base_ok(fuzz_image_row.url, fuzz_image_row.url_len));
        require(all_zero(fuzz_image_row.variant + fuzz_image_row.var_len,
                         sizeof fuzz_image_row.variant - fuzz_image_row.var_len));
        require(all_zero(fuzz_image_row.url + fuzz_image_row.url_len,
                         sizeof fuzz_image_row.url - fuzz_image_row.url_len));
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    d1_image_base_set fixed;
    d1_content_texts_put text_put;
    d1_content_tickets_put tick_put;
    d1_content_images_put img_put;
    jpull_tok_t tok;
    const char *base_url = "https://media.club.example/events/";
    ev_bytes tail = {0};
    if (size < 2u) return 0;
    memset(&fixed, 0, sizeof fixed);
    fixed.url_len = (uint16_t)strlen(base_url);
    tail.bytes = (const unsigned char *)base_url;
    tail.len = fixed.url_len;
    d1_content_base_from(&fixed, tail, &fuzz_base);
    d1_content_start(&content, (data[0] & 1u) != 0u ? &fuzz_base : NULL);
    tok = (jpull_tok_t){.kind = JP_STRING, .text = {(const char *)data + 2u, size - 2u}};
    if ((data[0] & 2u) != 0u) tok.kind = JP_NUMBER;
    d1_content_value(&content, &fuzz_base, (uint8_t)(D1_CONTENT_COL_DJS + (data[1] % 9u)), &tok);
    d1_content_finish(&content);
    check_texts(&text_put, d1_content_pack_texts(&content, &text_put, text_tail));
    check_tickets(&tick_put, d1_content_pack_tickets(&content, &tick_put, ticket_tail));
    check_images(&img_put, d1_content_pack_images(&content, &img_put, image_tail));
    return 0;
}
