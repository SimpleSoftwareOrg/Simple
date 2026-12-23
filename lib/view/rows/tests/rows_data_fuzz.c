#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/jdom/jdom.h"
#include "lib/view/rows/rows.h"

enum {
    FUZZ_TAIL_BYTES = 4096,
    FUZZ_JSON_BYTES = 65536,
    FUZZ_ARENA_BYTES = 4194304,
    FUZZ_WORDS_BYTES = 4096,
    FUZZ_TEXT_MAX = 24,
    FUZZ_KEYS = 4,
    FUZZ_SHAPES = 6,
    FUZZ_TAGS = 8
};

static const rows_field fuzz_columns[] = {
    {.name = "event", .shape = 1, .key = 0, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "title", .shape = 1, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "picture", .shape = 1, .key = 2, .kind = ROWS_COLUMN_PICTURE},
    {.name = "text", .shape = 2, .key = 0, .kind = ROWS_COLUMN_WORDS},
    {.name = "enabled", .shape = 2, .key = 1, .kind = ROWS_COLUMN_SWITCH},
    {.name = "text", .shape = 3, .key = 0, .kind = ROWS_COLUMN_WORDS},
    {.name = "step", .shape = 4, .key = 0, .kind = ROWS_COLUMN_IDENTITY},
};
static const rows_list fuzz_lists[] = {
    {.name = "posts", .shape = 2, .parent = 1}, {.name = "ready", .shape = 3, .parent = 2}, {.name = "steps", .shape = 4, .parent = 1}};
static const rows_table fuzz_table = {
    .columns = fuzz_columns, .lists = fuzz_lists, .shape = 1, .column_count = 7, .list_count = 3};

static unsigned char fuzz_tail[FUZZ_TAIL_BYTES];
static char fuzz_json[FUZZ_JSON_BYTES];
static char fuzz_words[FUZZ_WORDS_BYTES];
static _Alignas(16) unsigned char fuzz_arena[FUZZ_ARENA_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t fuzz_top_rows(const rows_data *data) {
    rows_place place = {0};
    uint32_t count = 0;
    while (rows_data_next(data, &place)) {
        require(place.start < place.end && place.end <= data->bytes);
        count++;
    }
    return count;
}

static bool fuzz_write(const rows_data *data, core_buf_t *json) {
    rows_words words = {.place = fuzz_words, .capacity = sizeof fuzz_words};
    json_writer_t writer;
    rows_place place = {0};
    bool written = true;
    require(core_buf_init(json, fuzz_json, sizeof fuzz_json) && json_w_init(&writer, json));
    json_w_begin_array(&writer);
    while (written && rows_data_next(data, &place)) written = rows_data_write(data, place, &words, &writer);
    json_w_end_array(&writer);
    require(!written || json_w_done(&writer));
    return written;
}

static void fuzz_parse(const core_buf_t *json, uint32_t expected) {
    const json_limits_t limits = {.max_depth = 16, .max_input = FUZZ_JSON_BYTES, .max_string = FUZZ_JSON_BYTES, .max_elements = FUZZ_JSON_BYTES};
    const json_value_t *root = NULL;
    core_arena_t arena;
    size_t offset = 0;
    require(core_arena_init(&arena, fuzz_arena, sizeof fuzz_arena));
    require(json_parse(&arena, core_buf_str(json), &limits, &root, &offset) == JSON_OK);
    require(json_type(root) == JSON_ARRAY && json_len(root) == expected);
}

static void fuzz_check(uint32_t bytes) {
    rows_data data;
    core_buf_t json;
    if (!rows_data_open(&data, fuzz_tail, bytes, &fuzz_table)) return;
    if (fuzz_write(&data, &json)) fuzz_parse(&json, fuzz_top_rows(&data));
}

static uint32_t fuzz_cell(rows *builder, const uint8_t *data, uint32_t left) {
    uint8_t key = data[0] / FUZZ_TAGS % FUZZ_KEYS;
    uint32_t length = left - 1 < data[0] % FUZZ_TEXT_MAX ? left - 1 : data[0] % FUZZ_TEXT_MAX;
    core_str_t text = {(const char *)data + 1, length};
    switch (data[0] % FUZZ_TAGS) {
    case 0: rows_begin(builder, data[0] / FUZZ_TAGS % FUZZ_SHAPES); return 1;
    case 1: rows_text(builder, key, text); return 1 + length;
    case 2: rows_text_spaced(builder, key, text); return 1 + length;
    case 3: rows_text_masked(builder, key, text, ROWS_MASK_QUESTION); return 1 + length;
    case 4: rows_text_data(builder, key, text); return 1 + length;
    case 5: rows_unsigned_data(builder, key, (uint64_t)data[0] << (data[0] % 57u)); return 1;
    case 6: rows_cents(builder, key, -(int64_t)data[0]); return 1;
    default: rows_literal(builder, "\n"); return 1;
    }
}

static uint32_t fuzz_build(const uint8_t *data, uint32_t size) {
    rows builder = {.bytes = fuzz_tail, .capacity = FUZZ_TAIL_BYTES, .data = true};
    uint32_t offset = 0;
    while (offset < size) offset += fuzz_cell(&builder, data + offset, size - offset);
    return builder.used;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t bytes = size < FUZZ_TAIL_BYTES ? (uint32_t)size : FUZZ_TAIL_BYTES;
    if (bytes > 0) memcpy(fuzz_tail, data, bytes);
    fuzz_check(bytes);
    fuzz_check(fuzz_build(data, bytes));
    return 0;
}
