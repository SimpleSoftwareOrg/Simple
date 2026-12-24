#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/eutime/eutime.h"
#include "tools/lake/usage/price/usage_price.h"

static bool take_field(core_str_t *rest, core_str_t *field) {
    static const core_str_t tab = {"\t", 1};
    core_str_t line = *rest;
    return core_str_split_once(line, tab, field, rest);
}

static bool text_fits(core_str_t text, size_t most) {
    size_t index;
    if (text.len == 0 || text.len > most) return false;
    for (index = 0; index < text.len; index++) {
        if (text.ptr[index] < 0x20 || text.ptr[index] > 0x7e) return false;
    }
    return true;
}

static bool take_model(core_str_t *rest, usage_price_row *row) {
    core_str_t field;
    if (!take_field(rest, &field) || !text_fits(field, USAGE_TEXT_BYTES)) return false;
    memcpy(row->model, field.ptr, field.len);
    return true;
}

static bool number_of(core_str_t field, uint64_t *number) {
    if (field.len > 1 && field.ptr[0] == '0') return false;
    return core_parse_u64(field, number);
}

static bool take_prices(core_str_t *rest, usage_price_row *row) {
    static const core_str_t unknown = {"-", 1};
    core_str_t field;
    uint32_t column;
    for (column = 0; column < USAGE_PRICE_COLUMNS; column++) {
        if (!take_field(rest, &field)) return false;
        if (core_str_eq(field, unknown)) continue;
        if (!number_of(field, &row->prices[column])) return false;
        row->known = (uint8_t)(row->known | (1u << column));
    }
    return true;
}

static bool take_row(core_str_t line, usage_price_row *row) {
    core_str_t field;
    memset(row, 0, sizeof *row);
    if (!take_model(&line, row)) return false;
    if (!take_field(&line, &field) || !eutime_day_from_text(field, &row->from_day)) return false;
    if (!take_field(&line, &field) || !number_of(field, &row->above_prompt)) return false;
    return take_prices(&line, row) && text_fits(line, USAGE_PRICE_SOURCE_BYTES);
}

static bool is_repeated(const usage_prices *prices, const usage_price_row *row) {
    uint32_t index;
    for (index = 0; index < prices->count; index++) {
        const usage_price_row *other = &prices->rows[index];
        if (other->from_day != row->from_day || other->above_prompt != row->above_prompt) continue;
        if (strcmp(other->model, row->model) == 0) return true;
    }
    return false;
}

static usage_prices_rc add_line(usage_prices *prices, core_str_t line) {
    usage_price_row *row;
    if (prices->count >= USAGE_PRICE_ROWS) return USAGE_PRICES_FULL;
    row = &prices->rows[prices->count];
    if (!take_row(line, row)) return USAGE_PRICES_MALFORMED;
    if (is_repeated(prices, row)) return USAGE_PRICES_REPEATED;
    prices->count++;
    return USAGE_PRICES_OK;
}

usage_prices_rc usage_prices_read(usage_prices *prices, core_str_t text) {
    static const core_str_t end = {"\n", 1};
    usage_prices_rc result = USAGE_PRICES_OK;
    prices->count = 0;
    prices->line = 0;
    while (result == USAGE_PRICES_OK && text.len > 0) {
        core_str_t line;
        core_str_t rest;
        bool whole = core_str_split_once(text, end, &line, &rest);
        prices->line++;
        result = whole ? add_line(prices, line) : USAGE_PRICES_MALFORMED;
        text = rest;
    }
    if (result != USAGE_PRICES_OK) prices->count = 0;
    return result;
}
