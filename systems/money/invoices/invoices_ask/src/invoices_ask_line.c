#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/narrow.h"
#include "lib/view/argnum/argnum.h"
#include "lib/view/argtext/argtext.h"
#include "systems/money/invoices/invoices_ask/src/invoices_ask_glue.h"

enum { PREFIX_BYTES = 16, LINE_KEYS = 6, QUANTITY_WHOLE = 7, QUANTITY_DECIMALS = 3, RATE_WHOLE = 3, RATE_DECIMALS = 1, DECIMAL_BASE = 10 };

static const char *const line_names[LINE_KEYS] = {"code", "name", "quantity", "unit", "net_unit_price", "vat_percent"};
static const char *const unit_words[INVOICES_UNIT_MAX] = {"piece", "pack", "litre", "kilogram"};

static const args_field code_field = {.name = "code", .wrong = ".code: give at most 24 bytes of text without line breaks.",
                                      .low = 0, .high = INVOICES_LINE_CODE_MAX};
static const args_field name_field = {.name = "name", .missing = ".name: required.",
                                      .wrong = ".name: give 1 to 48 bytes of text without line breaks.", .low = 1,
                                      .high = INVOICES_LINE_NAME_MAX};
static const args_field price_field = {.name = "net_unit_price", .missing = ".net_unit_price: required.",
                                       .wrong = ".net_unit_price: give EUR with at most two decimals, at most 1000000.",
                                       .low = -INVOICES_LINE_PRICE_MAX, .high = INVOICES_LINE_PRICE_MAX};

typedef struct scaled_rule {
    const char *name;
    const char *missing;
    const char *wrong;
    int64_t high;
    uint8_t whole;
    uint8_t decimals;
    bool minus;
    uint8_t reserved[5];
} scaled_rule;

static const scaled_rule quantity_rule = {
    "quantity", ".quantity: required.",
    ".quantity: give a number with at most three decimals, at most 1000000 either way.", INVOICES_LINE_QUANTITY_MAX,
    QUANTITY_WHOLE, QUANTITY_DECIMALS, true, {0}};
static const scaled_rule rate_rule = {"vat_percent", ".vat_percent: required.",
                                      ".vat_percent: give a percent from 0 to 100 with at most one decimal.",
                                      INVOICES_LINE_VAT_MAX, RATE_WHOLE, RATE_DECIMALS, false, {0}};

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

static bool scaled_text(core_str_t text, const scaled_rule *rule, int64_t *value) {
    bool minus = text.len > 0u && text.ptr[0] == '-';
    size_t index = minus && rule->minus ? 1u : 0u;
    int64_t whole = 0;
    int64_t part = 0;
    if (!digits_into(text, &index, rule->whole, &whole) || !decimals_into(text, &index, rule->decimals, &part)) return false;
    for (uint8_t step = 0; step < rule->decimals; step++) whole *= DECIMAL_BASE;
    *value = minus ? -(whole + part) : whole + part;
    return index == text.len;
}

static void read_scaled(args_reader *reader, const scaled_rule *rule, int64_t *value) {
    args_field field = {.name = rule->name, .missing = rule->missing, .wrong = rule->wrong};
    const json_value_t *member = NULL;
    core_str_t text = {NULL, 0};
    if (args_presence(reader, &field, &member) != ARGS_GIVEN) return;
    if (!json_number_text(member, &text) || !scaled_text(text, rule, value) || *value > rule->high || *value < -rule->high) {
        args_fail(reader, rule->wrong);
    }
}

static void read_unit(args_reader *reader, uint8_t *unit) {
    args_field field = {.name = "unit", .missing = ".unit: required.",
                        .wrong = ".unit: give piece, pack, litre or kilogram."};
    const json_value_t *member = NULL;
    core_str_t word = {NULL, 0};
    if (args_presence(reader, &field, &member) != ARGS_GIVEN) return;
    for (uint8_t index = 0; index < INVOICES_UNIT_MAX && json_get_str(member, &word); index++) {
        if (core_str_eq(word, core_str_from_cstr(unit_words[index]))) *unit = (index + 1u) & UINT8_MAX;
    }
    if (*unit == 0u) args_fail(reader, field.wrong);
}

static void read_texts(args_reader *reader, invoices_line *line) {
    core_str_t code = {NULL, 0};
    core_str_t name = {NULL, 0};
    if (argtext_printable(reader, &code_field, &code) == ARGS_GIVEN && code.len > 0u) memcpy(line->code, code.ptr, code.len);
    if (argtext_printable(reader, &name_field, &name) == ARGS_GIVEN) memcpy(line->name, name.ptr, name.len);
}

static void read_numbers(args_reader *reader, invoices_line *line) {
    int64_t price = 0;
    int64_t rate = 0;
    read_scaled(reader, &quantity_rule, &line->quantity_milli);
    read_unit(reader, &line->unit);
    if (argnum_cents_9(reader, &price_field, &price) == ARGS_GIVEN && !core_narrow_i32(price, &line->net_unit_cents)) {
        args_fail(reader, price_field.wrong);
    }
    read_scaled(reader, &rate_rule, &rate);
    if (rate >= 0 && rate <= INVOICES_LINE_VAT_MAX) {
        line->vat_permille = core_at_most_u16((uint64_t)rate, INVOICES_LINE_VAT_MAX);
    }
}

static void put_place(core_buf_t *text, uint32_t index) {
    core_buf_put_str(text, core_str_from_cstr("lines["));
    core_buf_put_u64(text, index);
    core_buf_put_char(text, ']');
}

static bool line_shape(const invoices_ask_run *run, const json_value_t *item, uint32_t index) {
    args_keys keys = {.names = line_names, .count = LINE_KEYS, .echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ",
                      .after = "."};
    char room[PREFIX_BYTES];
    core_buf_t prefix;
    CORE_BUF_START(&prefix, room);
    put_place(&prefix, index);
    if (json_type(item) != JSON_OBJECT) {
        args_fail(run->reader, "");
        put_place(run->reader->text, index);
        core_buf_put_str(run->reader->text, core_str_from_cstr(": give an object with name, quantity, unit, net_unit_price and vat_percent."));
        return false;
    }
    core_buf_put_char(&prefix, '.');
    return args_known_in(run->reader, item, &keys, core_buf_str(&prefix));
}

void invoices_ask_read_line(const invoices_ask_run *run, const json_value_t *item, uint32_t index, invoices_line *line) {
    args_reader *reader = run->reader;
    const json_value_t *root = reader->root;
    size_t mark = core_buf_str(reader->text).len;
    memset(line, 0, sizeof *line);
    if (!line_shape(run, item, index)) return;
    put_place(reader->text, index);
    reader->root = item;
    read_texts(reader, line);
    read_numbers(reader, line);
    reader->root = root;
    if (!args_failing(reader)) core_buf_truncate(reader->text, mark);
}
