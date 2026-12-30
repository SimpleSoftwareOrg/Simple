#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/argday/argday.h"
#include "lib/view/argnum/argnum.h"
#include "lib/view/argtext/argtext.h"
#include "systems/trade/mix/mix_scheme/src/mix_scheme_part.h"

enum { SET_KEYS = 6, ROW_KEYS = 4, PREFIX_BYTES = 16 };

static const char *const set_names[SET_KEYS] = {"series_id", "date", "from_date", "rows", "series", "from"};
static const char *const row_names[ROW_KEYS] = {"who", "product", "price", "visitors"};

static const args_field series_field = {.name = "series_id", .wrong = "series_id: give a series id, as the calendar shows it.",
                                        .bad = "series_id: give a series id, as the calendar shows it."};
static const args_field date_field = {.name = "date", .wrong = "date: give a night as YYYY-MM-DD."};
static const args_field from_field = {.name = "from_date", .wrong = "from_date: give a night as YYYY-MM-DD."};
static const args_field who_field = {.name = "who", .wrong = ".who: give at most 31 bytes of text.",
                                     .bad = ".who: give at most 31 bytes of text.", .low = 1, .high = MIX_SCHEME_WHO_BYTES - 1};
static const args_field product_field = {.name = "product", .wrong = ".product: give a product number from 1 to 4294967295.", .low = 1,
                                         .high = UINT32_MAX};
static const args_field price_field = {.name = "price", .wrong = ".price: give euro from 0 to 1000 with at most two decimals.",
                                       .bad = ".price: give euro from 0 to 1000 with at most two decimals.", .low = 0,
                                       .high = MIX_SCHEME_PRICE_MAX};
static const args_field visitors_field = {.name = "visitors", .missing = ".visitors: required.",
                                          .wrong = ".visitors: give a whole number from 1 to 10.", .low = 1,
                                          .high = MIX_SCHEME_VISITORS_MAX};

static void put_place(core_buf_t *text, uint32_t index) {
    core_buf_put_str(text, core_str_from_cstr("rows["));
    core_buf_put_u64(text, index);
    core_buf_put_char(text, ']');
}

static bool row_shape(const mix_scheme_run *run, const json_value_t *item, uint32_t index) {
    args_keys keys = {.names = row_names, .count = ROW_KEYS, .echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ",
                      .after = "."};
    char room[PREFIX_BYTES];
    core_buf_t prefix;
    CORE_BUF_START(&prefix, room);
    put_place(&prefix, index);
    if (json_type(item) != JSON_OBJECT) {
        args_fail(run->reader, "");
        put_place(run->reader->text, index);
        core_buf_put_str(run->reader->text, core_str_from_cstr(": give an object with visitors and a product, a price or both."));
        return false;
    }
    core_buf_put_char(&prefix, '.');
    return args_known_in(run->reader, item, &keys, core_buf_str(&prefix));
}

static void read_product(args_reader *reader, mix_scheme_row *row) {
    uint64_t number = 0;
    if (args_u64(reader, &product_field, &number) != ARGS_GIVEN) return;
    if (!core_narrow_u32(number, &row->pos_id)) args_fail(reader, product_field.wrong);
}

static void read_members(args_reader *reader, mix_scheme_row *row) {
    core_str_t who = {NULL, 0};
    int64_t cents = MIX_SCHEME_ANY_PRICE;
    if (argtext_printable(reader, &who_field, &who) == ARGS_GIVEN) memcpy(row->who, who.ptr, who.len);
    read_product(reader, row);
    if (argnum_pos_price(reader, &price_field, &cents) != ARGS_GIVEN) cents = MIX_SCHEME_ANY_PRICE;
    row->visitors = core_at_most_u8(args_u64_or(reader, &visitors_field, 0), MIX_SCHEME_VISITORS_MAX);
    if (cents >= 0 && !core_narrow_i32(cents, &row->price_cents)) args_fail(reader, price_field.wrong);
    if (args_failing(reader) || row->pos_id != 0u || row->price_cents > 0) return;
    args_fail(reader, row->price_cents == 0 ? ": a price of 0 needs a product." : ": give a product, a price or both.");
}

static bool in_menu(const mix_scheme_run *run, uint32_t pos_id) {
    if (pos_id == 0u) return true;
    for (uint32_t index = 0; index < run->sales->item_count && index < MIX_SALES_ITEMS; index++) {
        if (run->sales->items[index].pos_id == pos_id) return true;
    }
    return false;
}

static void read_row(mix_scheme_run *run, const json_value_t *item, uint32_t index) {
    args_reader *reader = run->reader;
    const json_value_t *root = reader->root;
    mix_scheme_row *row = &run->scratch->wanted.rows[index];
    size_t mark = core_buf_str(reader->text).len;
    row->price_cents = MIX_SCHEME_ANY_PRICE;
    if (!row_shape(run, item, index)) return;
    put_place(reader->text, index);
    reader->root = item;
    read_members(reader, row);
    if (!args_failing(reader) && !in_menu(run, row->pos_id)) args_fail(reader, ".product: not in the menu yet.");
    reader->root = root;
    if (!args_failing(reader)) core_buf_truncate(reader->text, mark);
}

static void read_rows(mix_scheme_run *run) {
    const json_value_t *list = args_value(run->reader, "rows");
    if (args_failing(run->reader)) return;
    if (list == NULL) {
        args_fail(run->reader, "rows: required; an empty list removes the scheme.");
        return;
    }
    if (json_type(list) != JSON_ARRAY || json_len(list) > MIX_SCHEME_ROWS_MAX) {
        args_fail(run->reader, "rows: give a list of at most 8 rows.");
        return;
    }
    for (uint8_t index = 0; index < json_len(list) && !args_failing(run->reader); index++) {
        read_row(run, json_at(list, index), index);
        run->scratch->wanted.key.count++;
    }
}

static void read_key(mix_scheme_run *run) {
    mix_scheme_set *key = &run->scratch->wanted.key;
    args_field named = args_old_spelling(run->reader, &series_field, "series");
    args_field since = args_old_spelling(run->reader, &from_field, "from");
    bool series = argtext_uuid(run->reader, &named, key->series) == ARGS_GIVEN;
    bool date = argday_day_2000(run->reader, &date_field, &key->night) == ARGS_GIVEN;
    bool from = argday_day_2000(run->reader, &since, &key->from_night) == ARGS_GIVEN;
    if (args_failing(run->reader)) return;
    if (series == date) args_fail(run->reader, "give series_id or date, one of them.");
    else if (from && !series) args_fail(run->reader, "from_date: only with series_id.");
    else if (series && !mix_scheme_series_known(run->book, key->series)) args_fail(run->reader, "series_id: no event of this series is known.");
}

bool mix_scheme_parse(mix_scheme_run *run) {
    args_keys keys = {.names = set_names, .count = SET_KEYS, .echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ",
                      .after = "."};
    args_known(run->reader, &keys);
    if (args_failing(run->reader)) return false;
    read_key(run);
    read_rows(run);
    if (!args_failing(run->reader) && !mix_scheme_has_room(run->book, &run->scratch->wanted.key)) {
        args_fail(run->reader, "no more price schemes fit; 128 are kept.");
    }
    return !args_failing(run->reader);
}

bool mix_scheme_empty_args(const mix_scheme_run *run) {
    static const char *const none[1] = {""};
    args_keys keys = {.names = none, .count = 0, .echo = ARGS_ECHO_QUESTION, .before = "unknown argument: ", .after = "."};
    args_known(run->reader, &keys);
    return !args_failing(run->reader);
}
