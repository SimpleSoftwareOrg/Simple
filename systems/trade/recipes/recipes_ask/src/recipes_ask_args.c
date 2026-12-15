#include <stdbool.h>
#include <stdint.h>

#include "lib/view/argtext/argtext.h"
#include "systems/trade/recipes/recipes_ask/src/recipes_ask_glue.h"

enum { WHOLE_DIGITS = 6, DECIMAL_DIGITS = 3, DECIMAL_BASE = 10, MILLI = 1000 };

static const char recipes_ask_decimal[] = "0123456789";

static bool digit_of(char letter, int32_t *value) {
    for (int32_t index = 0; index < DECIMAL_BASE; index++) {
        if (recipes_ask_decimal[index] != letter) continue;
        *value = index;
        return true;
    }
    return false;
}

static bool digits_of(core_str_t text, size_t *index, size_t most, int32_t *value) {
    size_t first = *index;
    int32_t digit = 0;
    while (*index < text.len && *index - first < most && digit_of(text.ptr[*index], &digit)) {
        *value = *value * DECIMAL_BASE + digit;
        (*index)++;
    }
    return *index > first;
}

static bool milli_text(core_str_t text, int32_t *value) {
    size_t index = 0;
    size_t first = 0;
    int32_t whole = 0;
    int32_t part = 0;
    if (!digits_of(text, &index, WHOLE_DIGITS, &whole)) return false;
    *value = whole * MILLI;
    if (index == text.len) return true;
    if (text.ptr[index] != '.') return false;
    index++;
    first = index;
    if (!digits_of(text, &index, DECIMAL_DIGITS, &part) || index != text.len) return false;
    for (size_t decimals = index - first; decimals < DECIMAL_DIGITS; decimals++) part *= DECIMAL_BASE;
    *value += part;
    return true;
}

args_rc recipes_ask_milli(args_reader *reader, const args_field *field, int32_t *value) {
    const json_value_t *member = NULL;
    core_str_t text = {NULL, 0};
    int32_t milli = 0;
    args_rc presence = args_presence(reader, field, &member);
    if (presence != ARGS_GIVEN) return presence;
    if (!json_number_text(member, &text) && !json_get_str(member, &text)) {
        args_fail(reader, field->wrong);
        return ARGS_FAILED;
    }
    if (!milli_text(text, &milli) || milli < field->low || milli > field->high) {
        args_fail(reader, field->bad);
        return ARGS_FAILED;
    }
    *value = milli;
    return ARGS_GIVEN;
}

args_rc recipes_ask_unit(args_reader *reader, const args_field *field, uint8_t *value) {
    const json_value_t *member = NULL;
    core_str_t text = {NULL, 0};
    args_rc presence = args_presence(reader, field, &member);
    if (presence != ARGS_GIVEN) return presence;
    if (!json_get_str(member, &text)) {
        args_fail(reader, field->wrong);
        return ARGS_FAILED;
    }
    if (core_str_eq(text, core_str_from_cstr("ml"))) {
        *value = RECIPES_UNIT_ML;
    } else if (core_str_eq(text, core_str_from_cstr("piece")) || core_str_eq(text, core_str_from_cstr("pieces"))) {
        *value = RECIPES_UNIT_PIECE;
    } else {
        args_fail(reader, field->bad);
        return ARGS_FAILED;
    }
    return ARGS_GIVEN;
}

args_rc recipes_ask_product(args_reader *reader, const args_field *field, uint32_t *value) {
    uint64_t read = 0;
    args_rc result = argtext_product_id(reader, field, &read);
    if (result != ARGS_GIVEN) return result;
    if (read > UINT32_MAX) {
        args_fail(reader, field->bad);
        return ARGS_FAILED;
    }
    *value = read & UINT32_MAX;
    return ARGS_GIVEN;
}

const recipes_item *recipes_ask_stock(args_reader *reader, const recipes_book *book, uint32_t stock, const char *name) {
    const recipes_item *item = recipes_book_item(book, stock);
    if (item == NULL || item->status != POS_STATUS_NORMAL) {
        recipes_ask_fail_id(reader, name, stock, " is not on the POS menu");
        return NULL;
    }
    if (!recipes_book_is_stock(book, item)) {
        recipes_ask_fail_id(reader, name, stock, " is not in a Stock: category");
        return NULL;
    }
    return item;
}
