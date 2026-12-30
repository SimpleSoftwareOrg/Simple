#ifndef SYSTEMS_OUTSIDE_D1_D1_ROW_D1_ROW_H
#define SYSTEMS_OUTSIDE_D1_D1_ROW_D1_ROW_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/jpull/jpull.h"
#include "systems/outside/d1/catalog/d1_catalog.h"
#include "systems/outside/d1/d1_text/d1_text.h"

enum {
    D1_ROW_NAME_MAX = D1_TEXT_NAME_MAX, D1_ROW_SLUG_BODY = D1_TEXT_SLUG_BODY, D1_ROW_LANG_BYTES = 2,
    D1_ROW_GUEST_MAX = 128, D1_ROW_PHONE_MAX = 32, D1_ROW_EMAIL_MAX = 128, D1_ROW_NOTES_MAX = 1024,
    D1_ROW_REASON_MAX = 128, D1_ROW_TEXT_ROOM = 1440
};

enum { D1_ROW_GUEST, D1_ROW_PHONE, D1_ROW_EMAIL, D1_ROW_NOTES, D1_ROW_REASON, D1_ROW_TEXTS };

enum { D1_ROW_NONE, D1_ROW_EVENT, D1_ROW_SERIES, D1_ROW_RESV, D1_ROW_MISSING };

enum { D1_ROW_STATUS_ACTIVE = 1, D1_ROW_STATUS_CANCELLED = 2 };

enum {
    D1_ROW_COL_ID, D1_ROW_COL_EVENT, D1_ROW_COL_TBL, D1_ROW_COL_PARTY, D1_ROW_COL_ARRIVAL, D1_ROW_COL_STATUS,
    D1_ROW_COL_CANCELLED, D1_ROW_COL_CREATED, D1_ROW_COL_UPDATED, D1_ROW_COL_LANG, D1_ROW_COL_NAME,
    D1_ROW_COL_PHONE, D1_ROW_COL_EMAIL, D1_ROW_COL_NOTES, D1_ROW_COL_REASON, D1_ROW_COL_KEY,
    D1_ROW_COL_STARTS, D1_ROW_COL_ENDS, D1_ROW_COL_BRAND, D1_ROW_COL_SERIES, D1_ROW_COL_EXTRA,
    D1_ROW_COL_SOLD_OUT, D1_ROW_COL_KIND, D1_ROW_COLS, D1_ROW_COL_NONE = D1_ROW_COLS
};

typedef struct d1_row {
    uint32_t seen, good, bad;
    uint16_t arrival_min;
    uint16_t text_len[D1_ROW_TEXTS];
    uint8_t ident[D1_ID_BYTES], event[D1_ID_BYTES], series[D1_ID_BYTES];
    int64_t starts_ms, ends_ms, created_ms, updated_ms, cancelled_ms, key_ms;
    uint8_t party, status, kind, flags, brand, extra, name_len, slug_len;
    bool cancelled_set, slug_fits;
    char lang[D1_ROW_LANG_BYTES];
    char table[D1_TABLE_BYTES];
    char name[D1_ROW_NAME_MAX];
    char slug_body[D1_ROW_SLUG_BODY];
    char text[D1_ROW_TEXT_ROOM];
} d1_row;

typedef struct d1_row_scope {
    const d1_brand_row *brands;
    uint8_t count;
    uint8_t family;
} d1_row_scope;

__attribute__((warn_unused_result)) uint8_t d1_row_key(d1_row *row, uint32_t columns, core_str_t name);
void d1_row_value(d1_row *row, const d1_row_scope *scope, uint8_t column, const jpull_tok_t *tok);
__attribute__((warn_unused_result)) bool d1_row_ok(const d1_row *row, uint8_t column);
__attribute__((warn_unused_result)) bool d1_row_whole(const d1_row *row, uint32_t columns, uint32_t need);
__attribute__((warn_unused_result)) core_str_t d1_row_text(const d1_row *row, size_t field);
__attribute__((warn_unused_result)) bool d1_row_brand_usable(const d1_brand_row *brand);

#endif
