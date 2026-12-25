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

#endif
