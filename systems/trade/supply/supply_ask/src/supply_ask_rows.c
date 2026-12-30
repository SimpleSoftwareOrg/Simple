#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/view/argtext/argtext.h"
#include "systems/trade/supply/supply_ask/src/supply_ask_glue.h"

enum { ROW_KEYS = 3, PREFIX_BYTES = 24 };

static const char *const row_names[ROW_KEYS] = {"code", "net_price", "vat_percent"};

static const args_field code_field = {.name = "code", .missing = ".code: required.",
                                      .wrong = ".code: give 1 to 24 bytes of text without line breaks.",
                                      .bad = ".code: give 1 to 24 bytes of text without line breaks.", .low = 1, .high = SUPPLY_CODE_BYTES};
static const supply_ask_rule price_rule = {.name = "net_price", .missing = ".net_price: required.",
                                           .wrong = ".net_price: give EUR from 0 to 1000000 with at most two decimals.",
                                           .low = 0, .high = SUPPLY_PRICE_CENTS_MAX, .whole = 7, .decimals = 2};
static const supply_ask_rule rate_rule = {.name = "vat_percent", .missing = ".vat_percent: required.",
                                          .wrong = ".vat_percent: give a percent from 0 to 100 with at most one decimal.",
                                          .low = 0, .high = SUPPLY_VAT_PERMILLE_MAX, .whole = 3, .decimals = 1};

static void put_place(core_buf_t *text, uint32_t index) {
    core_buf_put_str(text, core_str_from_cstr("rows["));
    core_buf_put_u64(text, index);
    core_buf_put_char(text, ']');
}

static bool row_shape(const supply_ask_run *run, const json_value_t *item, uint32_t index) {
    args_keys keys = {.names = row_names, .count = ROW_KEYS, .echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ",
                      .after = "."};
    char room[PREFIX_BYTES];
    core_buf_t prefix;
    CORE_BUF_START(&prefix, room);
    put_place(&prefix, index);
    if (json_type(item) != JSON_OBJECT) {
        args_fail(run->reader, "");
        put_place(run->reader->text, index);
        core_buf_put_str(run->reader->text, core_str_from_cstr(": give an object with code, net_price and vat_percent."));
        return false;
    }
    core_buf_put_char(&prefix, '.');
    return args_known_in(run->reader, item, &keys, core_buf_str(&prefix));
}

static void read_row(const supply_ask_run *run, const json_value_t *item, uint32_t index, supply_price_row *row) {
    args_reader *reader = run->reader;
    const json_value_t *root = reader->root;
    size_t mark = core_buf_str(reader->text).len;
    int64_t cents = 0;
    int64_t rate = 0;
    memset(row, 0, sizeof *row);
    if (!row_shape(run, item, index)) return;
    put_place(reader->text, index);
    reader->root = item;
    supply_ask_text(reader, &code_field, row->code, sizeof row->code);
    supply_ask_scaled(reader, &price_rule, &cents);
    supply_ask_scaled(reader, &rate_rule, &rate);
    reader->root = root;
    if (!core_narrow_i32(cents, &row->net_pack_cents)) args_fail(reader, price_rule.wrong);
    if (rate >= 0 && rate <= SUPPLY_VAT_PERMILLE_MAX) {
        row->vat_permille = core_at_most_u16((uint64_t)rate, SUPPLY_VAT_PERMILLE_MAX);
    }
    if (!args_failing(reader)) core_buf_truncate(reader->text, mark);
}

uint32_t supply_ask_read_rows(const supply_ask_run *run) {
    const json_value_t *list = args_value(run->reader, "rows");
    uint32_t count = 0;
    if (args_failing(run->reader)) return 0;
    if (list == NULL) {
        args_fail(run->reader, "rows: required.");
    } else if (json_type(list) != JSON_ARRAY || json_len(list) == 0u || json_len(list) > SUPPLY_ROWS_MAX) {
        args_fail(run->reader, "rows: give a list of 1 to 64 rows.");
    }
    for (; !args_failing(run->reader) && count < json_len(list); count++) {
        read_row(run, json_at(list, count), count, &run->scratch->rows[count]);
    }
    return count;
}
