#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"

typedef struct sheet_missing {
    const char *name;
    const char *words;
    uint32_t bit;
    uint8_t reserved[4];
} sheet_missing;

static const sheet_missing SHEET_MISSING[] = {
    {"leaves", "When this post goes out could not be read here.", POSTING_COLUMNS_UNREAD_LEAVES, {0}},
    {"title", "The name of the event could not be read here.", POSTING_COLUMNS_UNREAD_TITLE, {0}},
    {"day", "The day of the event could not be read here.", POSTING_COLUMNS_UNREAD_DAY, {0}},
    {"starts", "When the event begins and ends could not be read here.", POSTING_COLUMNS_UNREAD_STARTS, {0}},
    {"prices", "The prices could not be read in full here.", POSTING_COLUMNS_UNREAD_PRICES, {0}},
    {"button", "The button of this post could not be read here.", POSTING_COLUMNS_UNREAD_BUTTON, {0}},
    {"text", "The text of this post could not be shown here.", POSTING_COLUMNS_UNREAD_TEXT, {0}},
    {"pictures", "The pictures of this post could not be read here.", POSTING_COLUMNS_UNREAD_PICTURES, {0}},
    {"sentence", "There is more to say about this post than this page can show. Ask Claude.", POSTING_COLUMNS_UNREAD_SENTENCE, {0}}
};

static const uint32_t SHEET_NOT_ON_THE_PAGE = POSTING_COLUMNS_UNREAD_GOES_TO | POSTING_COLUMNS_UNREAD_DEED | POSTING_COLUMNS_UNREAD_HASH;

static void put_missing(rows *builder, const char *name, const char *words) {
    rows_begin(builder, POSTING_SHEETS_SHAPE_UNREAD);
    rows_text(builder, POSTING_SHEETS_UNREAD_KEY_ID, core_str_from_cstr(name));
    rows_text(builder, POSTING_SHEETS_UNREAD_KEY_TEXT, core_str_from_cstr(words));
}

void posting_sheets_put_unread(rows *builder, uint32_t unread) {
    uint32_t left = unread & ~SHEET_NOT_ON_THE_PAGE;
    for (uint32_t index = 0u; index < sizeof SHEET_MISSING / sizeof SHEET_MISSING[0]; index++) {
        if ((left & SHEET_MISSING[index].bit) == 0u) continue;
        put_missing(builder, SHEET_MISSING[index].name, SHEET_MISSING[index].words);
        left &= ~SHEET_MISSING[index].bit;
    }
    if (left != 0u) put_missing(builder, "other", "Something about this post could not be read here. Ask Claude.");
}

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
