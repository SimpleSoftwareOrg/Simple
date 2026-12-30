#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/view/argtext/argtext.h"
#include "systems/trade/supply/supply_ask/src/supply_ask_glue.h"

enum { DECIMAL_BASE = 10, EIK_SHORT = 9 };

static const args_field supplier_field = {.name = "supplier", .missing = "supplier: required; give the supplier's EIK.",
                                          .wrong = "supplier: give the supplier's EIK, 9 or 13 digits.",
                                          .bad = "supplier: give the supplier's EIK, 9 or 13 digits.", .low = 1, .high = 64};
static const args_field offset_field = {.name = "offset", .wrong = "offset: give a whole number from 0.",
                                        .bad = "offset: give a whole number from 0.", .low = 0, .high = UINT32_MAX};

static bool eik_shape(core_str_t text) {
    if (text.len != EIK_SHORT && text.len != SUPPLY_EIK_BYTES) return false;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char digit = (unsigned char)text.ptr[index];
        if (digit < '0' || digit > '9') return false;
    }
    return true;
}

void supply_ask_eik(args_reader *reader, const args_field *field, char eik[SUPPLY_EIK_BYTES]) {
    core_str_t text = {NULL, 0};
    if (argtext_printable(reader, field, &text) != ARGS_GIVEN) return;
    if (!eik_shape(text)) {
        args_fail(reader, field->bad);
        return;
    }
    memcpy(eik, text.ptr, text.len);
}

const supply_supplier *supply_ask_supplier(const supply_ask_run *run, char eik[SUPPLY_EIK_BYTES]) {
    const supply_supplier *supplier = NULL;
    supply_ask_eik(run->reader, &supplier_field, eik);
    if (args_failing(run->reader)) return NULL;
    supplier = supply_book_supplier(run->book, eik);
    if (supplier == NULL) {
        args_fail(run->reader, "supplier: no supplier has EIK ");
        core_buf_put_str(run->reader->text, (core_str_t){eik, supply_ask_bytes(eik, SUPPLY_EIK_BYTES)});
        core_buf_put_str(run->reader->text, core_str_from_cstr("; add it with set_supplier first."));
    }
    return supplier;
}

void supply_ask_text(args_reader *reader, const args_field *field, char *into, size_t room) {
    core_str_t text = {NULL, 0};
    if (argtext_printable(reader, field, &text) != ARGS_GIVEN) return;
    memcpy(into, text.ptr, text.len < room ? text.len : room);
}

static bool digits_into(core_str_t text, size_t *index, size_t most, int64_t *value) {
    size_t first = *index;
    while (*index < text.len && *index - first < most) {
        unsigned char digit = (unsigned char)text.ptr[*index];
        if (digit < '0' || digit > '9') break;
        *value = *value * DECIMAL_BASE + (digit - '0');
        (*index)++;
    }
    return *index > first;
}

static bool decimals_into(core_str_t text, size_t *index, uint8_t most, int64_t *part) {
    size_t first = *index + 1u;
    if (*index >= text.len || text.ptr[*index] != '.') return true;
    *index = first;
    if (!digits_into(text, index, most, part)) return false;
    for (size_t decimals = *index - first; decimals < most; decimals++) *part *= DECIMAL_BASE;
    return true;
}

static bool scaled_text(core_str_t text, const supply_ask_rule *rule, int64_t *value) {
    size_t index = 0;
    int64_t whole = 0;
    int64_t part = 0;
    if (!digits_into(text, &index, rule->whole, &whole) || !decimals_into(text, &index, rule->decimals, &part)) return false;
    for (uint8_t step = 0; step < rule->decimals; step++) whole *= DECIMAL_BASE;
    *value = whole + part;
    return index == text.len;
}

void supply_ask_scaled(args_reader *reader, const supply_ask_rule *rule, int64_t *value) {
    args_field field = {.name = rule->name, .missing = rule->missing, .wrong = rule->wrong};
    const json_value_t *member = NULL;
    core_str_t text = {NULL, 0};
    if (args_presence(reader, &field, &member) != ARGS_GIVEN) return;
    if (!json_number_text(member, &text) && !json_get_str(member, &text)) text = (core_str_t){NULL, 0};
    if (!scaled_text(text, rule, value) || *value < rule->low || *value > rule->high) args_fail(reader, rule->wrong);
}

uint32_t supply_ask_offset(const supply_ask_run *run) {
    uint64_t raw = args_u64_or(run->reader, &offset_field, 0);
    uint32_t value = 0;
    if (!core_narrow_u32(raw, &value)) return 0;
    return value;
}

void supply_ask_fail_id(args_reader *reader, const char *head, uint32_t number, const char *rest) {
    if (args_failing(reader)) return;
    args_fail(reader, head);
    core_buf_put_u64(reader->text, number);
    core_buf_put_str(reader->text, core_str_from_cstr(rest));
}
