#ifndef SYSTEMS_MONEY_POS_VIEW_PRODUCTS_TESTS_VIEW_PRODUCTS_DATA_KIT_H
#define SYSTEMS_MONEY_POS_VIEW_PRODUCTS_TESTS_VIEW_PRODUCTS_DATA_KIT_H

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/rows/rows.h"
#include "systems/money/pos/view_products/view_products.h"

typedef struct view_products_kit_bytes {
    const unsigned char *payload;
    uint32_t bytes;
    uint32_t reserved;
} view_products_kit_bytes;

static const uint64_t view_products_kit_page_conn = 13835058055282163719u;
static const uint64_t view_products_kit_text_conn = 9223372036854775815u;

static inline bool view_products_kit_open_payload(const view_products_kit_bytes *raw, const rows_table *table,
                                                  rows_data *data, call_reply *fixed) {
    rows_place found = {0};
    if (raw->bytes < CALL_REPLY_BYTES) return false;
    memcpy(fixed, raw->payload, sizeof *fixed);
    if (fixed->conn != view_products_kit_page_conn || fixed->overflow != 0u || fixed->is_error != 0u) return false;
    if (fixed->bytes != raw->bytes - CALL_REPLY_BYTES) return false;
    if (!rows_data_open(data, raw->payload + CALL_REPLY_BYTES, fixed->bytes, table)) return false;
    if (rows_data_unnamed(data, &found) || rows_data_idless(data, &found)) return false;
    return true;
}

static inline uint32_t view_products_kit_row_count(const rows_data *data) {
    rows_place place = {0};
    uint32_t count = 0;
    while (rows_data_next(data, &place)) count++;
    return count;
}

typedef struct view_products_kit_pair {
    const char *name;
    const char *value;
} view_products_kit_pair;

static inline bool view_products_kit_bytes_hold(const unsigned char *haystack, uint32_t length,
                                                const void *needle, size_t needle_len) {
    for (uint32_t offset = 0; offset + needle_len <= length; offset++) {
        if (memcmp(haystack + offset, needle, needle_len) == 0) return true;
    }
    return false;
}

static inline bool view_products_kit_cell_eq(const rows_data *data, rows_place place,
                                             const char *name, const char *expected) {
    char digits[ROWS_DIGITS_BYTES];
    core_str_t value = rows_data_text(data, place, core_str_from_cstr(name), digits);
    if (expected == NULL) return value.ptr == NULL;
    return value.ptr != NULL && core_str_eq(value, core_str_from_cstr(expected));
}

static inline bool view_products_kit_row_matches(const rows_data *data, const char *wanted,
                                                 const view_products_kit_pair *pairs, size_t count) {
    rows_place place = {0};
    while (rows_data_next(data, &place)) {
        if (!view_products_kit_cell_eq(data, place, "id", wanted)) continue;
        for (size_t index = 0; index < count; index++) {
            if (!view_products_kit_cell_eq(data, place, pairs[index].name, pairs[index].value)) return false;
        }
        return true;
    }
    return false;
}

static inline bool view_products_kit_field_eq(const rows_data *data, const char *wanted,
                                              const char *name, const char *expected) {
    view_products_kit_pair pair = {name, expected};
    return view_products_kit_row_matches(data, wanted, &pair, 1);
}

static inline uint32_t view_products_kit_parse_text_ids(const char *text, uint32_t length, char ids[][32], uint32_t cap) {
    const char *cursor = memchr(text, '\n', length);
    const char *end = text + length;
    uint32_t count = 0;
    while (cursor != NULL && cursor + 1 < end && count < cap) {
        const char *line = cursor + 1;
        const char *bar = strstr(line, " | ");
        size_t id_len = bar != NULL ? (size_t)(bar - line) : 0u;
        if (id_len == 0u || id_len >= 32u) break;
        memcpy(ids[count], line, id_len);
        ids[count][id_len] = '\0';
        count++;
        cursor = memchr(line, '\n', (size_t)(end - line));
    }
    return count;
}

static inline uint32_t view_products_kit_read_page_ids(const rows_data *data, char ids[][32], uint32_t cap) {
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    uint32_t count = 0;
    while (rows_data_next(data, &place) && count < cap) {
        core_str_t value = rows_data_text(data, place, core_str_from_cstr("id"), digits);
        if (value.len == 0u || value.len >= 32u) break;
        memcpy(ids[count], value.ptr, value.len);
        ids[count][value.len] = '\0';
        count++;
    }
    return count;
}

static inline bool view_products_kit_valid_utf8_cyrillic(const unsigned char *bytes, size_t len) {
    size_t pos = 0;
    while (pos < len) {
        if (bytes[pos] < 0x80u) {
            pos++;
            continue;
        }
        if ((bytes[pos] >= 0xC2u && bytes[pos] <= 0xDFu) && pos + 2u <= len && (bytes[pos + 1u] & 0xC0u) == 0x80u) {
            pos += 2u;
            continue;
        }
        return false;
    }
    return true;
}

#endif
