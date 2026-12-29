#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"
#include "systems/trade/mix/mix_views/mix_views_sheets.h"
#include "systems/trade/mix/mix_views/src/mix_views_part.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { NIGHT = 20462, ROWS_MOST = 24, LINES_MOST = 64, JSON_BYTES = 131072, ARENA_BYTES = 1048576, WORD_BYTES = 256 };

typedef struct fuzz_reader {
    const uint8_t *data;
    size_t size;
    size_t place;
} fuzz_reader;

static mix_sales_book book;
static mix_views_bar_scratch sheet_scratch;
static mix_views_scratch tool_scratch;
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
    }
}

static void build_lines(fuzz_reader *reader) {
    book.lines_written = next_byte(reader) % LINES_MOST;
    for (uint32_t index = 0; index < book.lines_written; index++) {
        mix_sales_line *line = &book.lines[index];
        line->item = next_byte(reader) % 10u + (next_byte(reader) % 16u == 0u ? 600u : 0u);
        line->quantity_milli = next_cents(reader);
        line->line_cents = next_cents(reader);
        line->flags = next_byte(reader) % 4u;
        line->category = next_byte(reader);
    }
}

static void build_row(fuzz_reader *reader, mix_sales_row *row) {
    *row = (mix_sales_row){.receipt = next_byte(reader) % 8u, .night = NIGHT + next_byte(reader) % 8 / 7};
    row->total_cents = next_cents(reader);
    row->line_first = next_byte(reader) % LINES_MOST;
    row->line_count = next_byte(reader) % 8u;
    row->reg = next_byte(reader) % 4u == 0u ? MIX_REG_DOOR : MIX_REG_BAR;
    row->status = next_byte(reader) % 8u == 0u ? MIX_STATUS_DELETED : MIX_STATUS_NORMAL;
    row->kind = next_byte(reader) % 4u == 0u ? MIX_KIND_REFUND : MIX_KIND_SALE;
    row->flags = next_byte(reader) % 16u | (next_byte(reader) % 8u == 0u ? 0u : MIX_ROW_LINES);
}

static int64_t number_of(const json_value_t *object, const char *key) {
    int64_t value = 0;
    if (!json_get_i64(json_obj_get(object, core_str_from_cstr(key)), &value)) abort();
    return value;
}

static int64_t total_of(const json_value_t *night, const char *list) {
    const json_value_t *found = json_obj_get(night, core_str_from_cstr(list));
    int64_t total = 0;
    for (size_t index = 0; index < json_len(found); index++) total += number_of(json_at(found, index), "amount");
    return total;
}

static int64_t gaps_of(const json_value_t *night) {
    static const char *const gaps[] = {"Discounts", "Receipts above their lines", "More sold than Money has", "Not broken down"};
    const json_value_t *lines = json_obj_get(night, core_str_from_cstr("lines"));
    int64_t total = 0;
    for (size_t index = 0; index < json_len(lines); index++) {
        core_str_t name = {0};
        if (!json_get_str(json_obj_get(json_at(lines, index), core_str_from_cstr("name")), &name)) abort();
        for (size_t gap = 0; gap < sizeof gaps / sizeof gaps[0]; gap++) {
            if (core_str_eq(name, core_str_from_cstr(gaps[gap]))) total += number_of(json_at(lines, index), "amount");
        }
    }
    return total;
}

static void check_amounts(const json_value_t *night, int64_t bar_cents) {
    const json_value_t *best = json_obj_get(night, core_str_from_cstr("best"));
    int64_t sellers = json_len(best) > 0 ? total_of(json_at(best, 0), "sellers") : 0;
    if ((json_len(json_obj_get(night, core_str_from_cstr("totals"))) > 0) != (sheet_scratch.receipts_with_lines > 0u)) abort();
    if (json_len(json_obj_get(night, core_str_from_cstr("totals"))) == 0) {
        if (json_len(best) != 0 || total_of(night, "lines") != 0) abort();
        return;
    }
    if (total_of(night, "totals") != bar_cents || total_of(night, "lines") != bar_cents) abort();
    if (sellers != total_of(night, "lines") - gaps_of(night)) abort();
}

static core_str_t plain(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static void check_sum(uint32_t bytes, int64_t bar_cents) {
    rows_words words = {.place = word, .capacity = sizeof word, .shown = plain, .broken = core_str_from_cstr("x")};
    json_writer_t writer;
    core_buf_t buffer;
    core_arena_t arena;
    rows_place row = {0};
    rows_data data;
    const json_value_t *night = NULL;
    if (!rows_data_open(&data, tail, bytes, &mix_views_bar_table) || !rows_data_next(&data, &row)) abort();
    if (!core_buf_init(&buffer, json, sizeof json) || !json_w_init(&writer, &buffer)) abort();
    if (!rows_data_write(&data, row, &words, &writer)) abort();
    (void)core_arena_init(&arena, arena_bytes, sizeof arena_bytes);
    if (json_parse(&arena, core_buf_str(&buffer), NULL, &night, NULL) != JSON_OK) abort();
    check_amounts(night, bar_cents);
}

static void check_income(void) {
    mix_views_run run = {.book = &book, .scratch = &tool_scratch, .query = {.first = NIGHT, .last = NIGHT}};
    mix_views_scan(&run);
    if (sheet_scratch.income_cents != tool_scratch.totals.bar_cents) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_reader reader = {.data = data, .size = size};
    uint32_t count = next_byte(&reader) % ROWS_MOST;
    uint32_t bytes = 0;
    int64_t bar_cents = next_cents(&reader);
    mix_views_bar_read read = {.book = &book, .scratch = &sheet_scratch, .bar_cents = bar_cents, .night = NIGHT};
    read.groups_most = next_byte(&reader) % 40u + 1u;
    read.products_most = next_byte(&reader) % 40u + 1u;
    build_names(&reader);
    build_lines(&reader);
    memset(book.rows, 0, ROWS_MOST * sizeof book.rows[0]);
    for (uint32_t index = 0; index < count; index++) build_row(&reader, &book.rows[index]);
    if (!mix_views_bar_collect(&read, tail, sizeof tail, &bytes)) abort();
    check_sum(bytes, bar_cents);
    check_income();
    return 0;
}
