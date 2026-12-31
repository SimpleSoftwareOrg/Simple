#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"
#include "lib/sim/testfit/testfit.h"
#include "systems/trade/mix/mix_attend/mix_attend_sheets.h"
#include "systems/trade/mix/mix_attend/src/mix_attend_part.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { NIGHT = 20462, ROWS_MOST = 24, LINES_MOST = 64, JSON_BYTES = 131072, ARENA_BYTES = 1048576, WORD_BYTES = 256 };

typedef struct fuzz_reader {
    const uint8_t *data;
    size_t size;
    size_t place;
} fuzz_reader;

static mix_sales_book book;
static mix_attend_door_scratch sheet_scratch;
static mix_attend_book entries;
static mix_scheme_book schemes;
static mix_free_book free_book;
static mix_attend_scratch tool_scratch;
static unsigned char tail[ROWS_TAIL_MAX];
static char json[JSON_BYTES];
static _Alignas(16) unsigned char arena_bytes[ARENA_BYTES];
static char word[WORD_BYTES];

static uint8_t next_byte(fuzz_reader *reader) {
    if (reader->place >= reader->size) return 0;
    return reader->data[reader->place++];
}

static int32_t next_cents(fuzz_reader *reader) {
    uint32_t value = 0;
    uint8_t width = next_byte(reader) % 4u;
    if (width == 0u) return (int32_t)(next_byte(reader) % 9u) * 100 - 400;
    for (uint8_t index = 0; index <= width; index++) value = value << 8u | next_byte(reader);
    return (int32_t)value;
}

static void build_names(fuzz_reader *reader) {
    book.category_count = next_byte(reader) % 66u;
    book.item_count = next_byte(reader) % 8u;
    for (uint32_t index = 0; index < 8u; index++) {
        memset(book.categories[index].name, next_byte(reader) % 4u == 0u ? 0 : 'a' + (int)index % 3, sizeof book.categories[index].name);
        memset(book.items[index].name, next_byte(reader) % 4u == 0u ? 0 : 'n', sizeof book.items[index].name);
        memset(book.items[index].inventory, '7', sizeof book.items[index].inventory);
        book.items[index].pos_id = next_byte(reader) % 6u;
        book.items[index].groups[0] = next_byte(reader) % 3u;
    }
}

static void build_rules(fuzz_reader *reader) {
    static const char word_of_entry[] = "\xd0\x92\xd1\x85\xd0\xbe\xd0\xb4";
    book.categories[0].group = 1;
    memset(book.categories[0].name, 0, sizeof book.categories[0].name);
    memcpy(book.categories[0].name, word_of_entry, sizeof word_of_entry - 1u);
    entries.count = next_byte(reader) % 10u;
    for (uint32_t index = 0; index < MIX_ENTRIES_MAX; index++) entries.pos_ids[index] = next_byte(reader) % 6u;
    schemes.scheme_count = next_byte(reader) % 2u;
    schemes.schemes[0].key.night = NIGHT;
    schemes.schemes[0].key.count = next_byte(reader) % 9u;
    for (uint32_t index = 0; index < MIX_SCHEME_ROWS_MAX; index++) {
        schemes.schemes[0].rows[index] = (mix_scheme_row){.price_cents = next_cents(reader), .pos_id = next_byte(reader) % 6u,
                                                          .visitors = next_byte(reader)};
    }
}

static void build_lines(fuzz_reader *reader) {
    book.lines_written = next_byte(reader) % LINES_MOST;
    for (uint32_t index = 0; index < book.lines_written; index++) {
        mix_sales_line *line = &book.lines[index];
        line->item = next_byte(reader) % 10u + (next_byte(reader) % 16u == 0u ? 600u : 0u);
        line->quantity_milli = next_cents(reader);
        line->line_cents = next_cents(reader);
        line->unit_cents = next_cents(reader);
        line->flags = next_byte(reader) % 4u;
        line->category = next_byte(reader);
    }
}

static void build_row(fuzz_reader *reader, mix_sales_row *row) {
    *row = (mix_sales_row){.receipt = next_byte(reader) % 8u, .night = NIGHT + next_byte(reader) % 8 / 7};
    row->total_cents = next_cents(reader);
    row->line_first = next_byte(reader) % LINES_MOST;
    row->line_count = next_byte(reader) % 8u;
    row->reg = next_byte(reader) % 6u;
    if (row->reg > MIX_REG_OTHER) row->reg = MIX_REG_DOOR;
    row->status = next_byte(reader) % 8u == 0u ? MIX_STATUS_DELETED : MIX_STATUS_NORMAL;
    row->kind = next_byte(reader) % 4u == 0u ? MIX_KIND_REFUND : MIX_KIND_SALE;
    row->flags = next_byte(reader) % 16u | (next_byte(reader) % 8u == 0u ? 0u : MIX_ROW_LINES);
}

static int64_t number_of(const json_value_t *object, const char *key) {
    int64_t value = 0;
    if (!json_get_i64(json_obj_get(object, core_str_from_cstr(key)), &value)) abort();
    return value;
}

static int64_t known_of(const json_value_t *night, const char *key) {
    return json_type(json_obj_get(night, core_str_from_cstr(key))) == JSON_NULL ? 0 : number_of(night, key);
}

static int64_t total_of(const json_value_t *night, const char *list) {
    const json_value_t *found = json_obj_get(night, core_str_from_cstr(list));
    int64_t total = 0;
    for (size_t index = 0; index < json_len(found); index++) total += number_of(json_at(found, index), "cents");
    return total;
}

static bool sold_is_known(const json_value_t *night) {
    core_str_t sold = {0};
    return json_get_str(json_obj_get(night, core_str_from_cstr("sold")), &sold) && core_str_eq(sold, core_str_from_cstr("known"));
}

static core_str_t plain(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static void check_door_sums(const json_value_t *night, int64_t door_cents) {
    int64_t tickets = total_of(night, "tickets") + known_of(night, "other_tickets_cents") + known_of(night, "not_tickets_cents");
    if (number_of(night, "door_cents") != door_cents) abort();
    if (!sold_is_known(night) && (sheet_scratch.sums.receipts_with_lines > 0u || sheet_scratch.sums.entry_lines > 0u)) abort();
    if (tickets - known_of(night, "discount_cents") + known_of(night, "above_cents") != known_of(night, "receipts_cents")) abort();
}

static void check_sum(uint32_t bytes, int64_t door_cents) {
    rows_words words = {.place = word, .capacity = sizeof word, .shown = plain, .broken = core_str_from_cstr("x")};
    json_writer_t writer;
    core_buf_t buffer;
    core_arena_t arena;
    rows_place row = {0};
    rows_data data;
    const json_value_t *night = NULL;
    if (!rows_data_open(&data, tail, bytes, &mix_attend_door_table) || !rows_data_next(&data, &row)) abort();
    if (!core_buf_init(&buffer, json, sizeof json) || !json_w_init(&writer, &buffer)) abort();
    if (!rows_data_write(&data, row, &words, &writer)) abort();
    (void)core_arena_init(&arena, arena_bytes, sizeof arena_bytes);
    if (json_parse(&arena, core_buf_str(&buffer), NULL, (json_output_t){&night, NULL}) != JSON_OK) abort();
    check_door_sums(night, door_cents);
}

static void check_against_the_tool(bool door_and_bar) {
    mix_attend_run run = {.book = &book, .entries = &entries, .schemes = &schemes, .free_book = &free_book,
                          .scratch = &tool_scratch, .query = {.first = NIGHT, .last = NIGHT}};
    const mix_attend_sums *tool = &tool_scratch.totals.all;
    const mix_attend_sums *sheet = &sheet_scratch.sums.visitors;
    mix_attend_scan(&run);
    if (sheet->paid_milli != tool->paid_milli || sheet->paid_most_milli != tool->paid_most_milli) abort();
    if (sheet->comps_milli != tool->comps_milli || sheet->comps_most_milli != tool->comps_most_milli) abort();
    if (sheet->hand_free_milli != tool->hand_free_milli) abort();
    if (sheet_scratch.sums.lines_gone != tool->lines_gone || sheet_scratch.sums.paid_only != tool->paid_only) abort();
    if (door_and_bar && sheet_scratch.sums.income_cents != tool->income_cents - tool->bar_cents) abort();
}

static void build_free(fuzz_reader *reader) {
    memset(&free_book, 0, sizeof free_book);
    free_book.count = next_byte(reader) % 2u;
    free_book.nights[0].night = NIGHT;
    free_book.nights[0].people = testfit_u16(next_byte(reader));
}

static void build_rows(fuzz_reader *reader, uint32_t count, bool door_and_bar) {
    memset(book.rows, 0, ROWS_MOST * sizeof book.rows[0]);
    for (uint32_t index = 0; index < count; index++) build_row(reader, &book.rows[index]);
    for (uint32_t index = 0; index < count; index++) {
        if (door_and_bar && book.rows[index].reg != MIX_REG_BAR) book.rows[index].reg = MIX_REG_DOOR;
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static mix_attend_door_read read;
    fuzz_reader reader = {.data = data, .size = size};
    uint32_t count = next_byte(&reader) % ROWS_MOST;
    uint32_t bytes = 0;
    int64_t door_cents = next_cents(&reader);
    bool door_and_bar = next_byte(&reader) % 2u == 0u;
    read = (mix_attend_door_read){.book = &book, .entries = &entries, .schemes = &schemes, .free_book = &free_book,
                                  .scratch = &sheet_scratch, .door_cents = door_cents, .night = NIGHT};
    build_names(&reader);
    build_rules(&reader);
    build_lines(&reader);
    build_free(&reader);
    build_rows(&reader, count, door_and_bar);
    if (!mix_attend_door_collect(&read, tail, sizeof tail, &bytes)) abort();
    check_sum(bytes, door_cents);
    check_against_the_tool(door_and_bar);
    return 0;
}
