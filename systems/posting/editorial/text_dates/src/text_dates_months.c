#include "systems/posting/editorial/text_dates/src/text_dates_internal.h"

static const text_dates_month_row TEXT_DATES_MONTH_TABLE[] = {
    {"january", 106u, 7u, 1u, 0u},
    {"february", 102u, 8u, 2u, 0u},
    {"march", 109u, 5u, 3u, 0u},
    {"april", 97u, 5u, 4u, 2u},
    {"may", 109u, 3u, 5u, 0u},
    {"june", 106u, 4u, 6u, 0u},
    {"july", 106u, 4u, 7u, 0u},
    {"august", 97u, 6u, 8u, 2u},
    {"september", 115u, 9u, 9u, 2u},
    {"october", 111u, 7u, 10u, 0u},
    {"november", 110u, 8u, 11u, 2u},
    {"december", 100u, 8u, 12u, 0u},
    {"jan", 106u, 3u, 1u, 3u},
    {"feb", 102u, 3u, 2u, 3u},
    {"mar", 109u, 3u, 3u, 1u},
    {"apr", 97u, 3u, 4u, 3u},
    {"jun", 106u, 3u, 6u, 3u},
    {"jul", 106u, 3u, 7u, 3u},
    {"aug", 97u, 3u, 8u, 3u},
    {"sep", 115u, 3u, 9u, 3u},
    {"sept", 115u, 4u, 9u, 3u},
    {"oct", 111u, 3u, 10u, 1u},
    {"nov", 110u, 3u, 11u, 3u},
    {"dec", 100u, 3u, 12u, 1u},
    {"januar", 106u, 6u, 1u, 2u},
    {"februar", 102u, 7u, 2u, 2u},
    {"m\xC3\xA4rz", 109u, 5u, 3u, 2u},
    {"mai", 109u, 3u, 5u, 2u},
    {"juni", 106u, 4u, 6u, 2u},
    {"juli", 106u, 4u, 7u, 2u},
    {"oktober", 111u, 7u, 10u, 2u},
    {"dezember", 100u, 8u, 12u, 2u},
    {"okt", 111u, 3u, 10u, 3u},
    {"dez", 100u, 3u, 12u, 3u},
    {"\xD1\x8F\xD0\xBD\xD1\x83\xD0\xB0\xD1\x80\xD0\xB8", 0x044Fu, 12u, 1u, 0u},
    {"\xD1\x84\xD0\xB5\xD0\xB2\xD1\x80\xD1\x83\xD0\xB0\xD1\x80\xD0\xB8", 0x0444u, 16u, 2u, 0u},
    {"\xD0\xBC\xD0\xB0\xD1\x80\xD1\x82", 0x043Cu, 8u, 3u, 0u},
    {"\xD0\xB0\xD0\xBF\xD1\x80\xD0\xB8\xD0\xBB", 0x0430u, 10u, 4u, 0u},
    {"\xD0\xBC\xD0\xB0\xD0\xB9", 0x043Cu, 6u, 5u, 0u},
    {"\xD1\x8E\xD0\xBD\xD0\xB8", 0x044Eu, 6u, 6u, 0u},
    {"\xD1\x8E\xD0\xBB\xD0\xB8", 0x044Eu, 6u, 7u, 0u},
    {"\xD0\xB0\xD0\xB2\xD0\xB3\xD1\x83\xD1\x81\xD1\x82", 0x0430u, 12u, 8u, 0u},
    {"\xD1\x81\xD0\xB5\xD0\xBF\xD1\x82\xD0\xB5\xD0\xBC\xD0\xB2\xD1\x80\xD0\xB8", 0x0441u, 18u, 9u, 0u},
    {"\xD0\xBE\xD0\xBA\xD1\x82\xD0\xBE\xD0\xBC\xD0\xB2\xD1\x80\xD0\xB8", 0x043Eu, 16u, 10u, 0u},
    {"\xD0\xBD\xD0\xBE\xD0\xB5\xD0\xBC\xD0\xB2\xD1\x80\xD0\xB8", 0x043Du, 14u, 11u, 0u},
    {"\xD0\xB4\xD0\xB5\xD0\xBA\xD0\xB5\xD0\xBC\xD0\xB2\xD1\x80\xD0\xB8", 0x0434u, 16u, 12u, 0u},
    {"\xD1\x8F\xD0\xBD.", 0x044Fu, 5u, 1u, 0u},
    {"\xD1\x84\xD0\xB5\xD0\xB2.", 0x0444u, 7u, 2u, 0u},
    {"\xD0\xBC\xD0\xB0\xD1\x80.", 0x043Cu, 7u, 3u, 0u},
    {"\xD0\xB0\xD0\xBF\xD1\x80.", 0x0430u, 7u, 4u, 0u},
    {"\xD0\xB0\xD0\xB2\xD0\xB3.", 0x0430u, 7u, 8u, 0u},
    {"\xD1\x81\xD0\xB5\xD0\xBF\xD1\x82.", 0x0441u, 9u, 9u, 0u},
    {"\xD0\xBE\xD0\xBA\xD1\x82.", 0x043Eu, 7u, 10u, 0u},
    {"\xD0\xBD\xD0\xBE\xD0\xB5\xD0\xBC.", 0x043Du, 9u, 11u, 0u},
    {"\xD0\xB4\xD0\xB5\xD0\xBA.", 0x0434u, 7u, 12u, 0u},
};

static bool text_dates_month_finish(text_dates_ctx *ctx, size_t pos, uint8_t kind, size_t *end) {
    if (pos < ctx->text.len) {
        uint32_t point = 0u;
        size_t width = 0u;
        bool valid = text_dates_decode(ctx, pos, &point, &width);
        if (valid && (text_dates_is_letter_point(point) || text_dates_point_is_digit(point))) {
            return false;
        }
        if ((kind & TEXT_DATES_MONTH_SHORT) != 0u && text_dates_byte(ctx, pos) == '.') {
            pos += 1u;
        }
    }
    *end = pos;
    return true;
}

static bool text_dates_month_row_at(text_dates_ctx *ctx, size_t pos, const text_dates_month_row *row, size_t *end) {
    core_str_t word = {.ptr = row->name, .len = (size_t)row->length};
    size_t text_pos = 0u;
    if (!text_dates_match_prefix(ctx, pos, word, &text_pos)) {
        return false;
    }
    return text_dates_month_finish(ctx, text_pos, row->kind, end);
}

bool text_dates_month_at(text_dates_ctx *ctx, size_t pos, text_dates_month *found) {
    if (pos >= ctx->text.len) return false;
    uint32_t first_point = 0u;
    size_t first_width = 0u;
    if (!text_dates_decode(ctx, pos, &first_point, &first_width)) return false;
    uint32_t folded = text_dates_fold_point(first_point);
    size_t count = sizeof TEXT_DATES_MONTH_TABLE / sizeof TEXT_DATES_MONTH_TABLE[0];
    for (size_t idx = 0u; idx < count; idx++) {
        if (TEXT_DATES_MONTH_TABLE[idx].first != folded) continue;
        size_t row_end = 0u;
        if (!text_dates_month_row_at(ctx, pos, &TEXT_DATES_MONTH_TABLE[idx], &row_end)) continue;
        *found = (text_dates_month){
            .start = pos,
            .end = row_end,
            .month = TEXT_DATES_MONTH_TABLE[idx].month,
            .is_german = (TEXT_DATES_MONTH_TABLE[idx].kind & TEXT_DATES_MONTH_GERMAN) != 0u ? 1u : 0u,
        };
        return true;
    }
    return false;
}
