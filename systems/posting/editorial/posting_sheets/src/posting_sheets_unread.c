#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"

typedef struct sheet_missing {
    const char *name;
    uint32_t bit;
    uint8_t reserved[4];
} sheet_missing;

static const sheet_missing SHEET_MISSING[] = {
    {"leaves", POSTING_COLUMNS_UNREAD_LEAVES, {0}},
    {"title", POSTING_COLUMNS_UNREAD_TITLE, {0}},
    {"day", POSTING_COLUMNS_UNREAD_DAY, {0}},
    {"starts", POSTING_COLUMNS_UNREAD_STARTS, {0}},
    {"prices", POSTING_COLUMNS_UNREAD_PRICES, {0}},
    {"button", POSTING_COLUMNS_UNREAD_BUTTON, {0}},
    {"text", POSTING_COLUMNS_UNREAD_TEXT, {0}},
    {"pictures", POSTING_COLUMNS_UNREAD_PICTURES, {0}},
    {"sentence", POSTING_COLUMNS_UNREAD_SENTENCE, {0}}
};

static const uint32_t SHEET_NOT_ON_THE_PAGE = POSTING_COLUMNS_UNREAD_GOES_TO | POSTING_COLUMNS_UNREAD_DEED | POSTING_COLUMNS_UNREAD_HASH;

void posting_sheets_put_not_read(rows *builder, uint32_t unread, core_str_t text) {
    uint32_t left = unread & ~SHEET_NOT_ON_THE_PAGE;
    for (uint32_t index = 0u; index < sizeof SHEET_MISSING / sizeof SHEET_MISSING[0]; index++) {
        const core_str_t name = core_str_from_cstr(SHEET_MISSING[index].name);
        if ((left & SHEET_MISSING[index].bit) != 0u) posting_sheets_put_what(builder, POSTING_SHEETS_SHAPE_UNREAD, name, SHEET_MISSING[index].name);
        left &= ~SHEET_MISSING[index].bit;
    }
    if (left != 0u) posting_sheets_put_what(builder, POSTING_SHEETS_SHAPE_UNREAD, core_str_from_cstr("other"), "other");
    if (posting_sheets_has_strange_signs(text)) posting_sheets_put_what(builder, POSTING_SHEETS_SHAPE_UNREAD, core_str_from_cstr("signs"), "signs");
}
