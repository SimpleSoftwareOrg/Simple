#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/rows/rows.h"

enum {
    FUZZ_TAIL_BYTES = 4096,
    FUZZ_JSON_BYTES = 65536,
    FUZZ_ARENA_BYTES = 4194304,
    FUZZ_WORDS_BYTES = 4096,
    FUZZ_TEXT_MAX = 24,
    FUZZ_KEYS = 4,
    FUZZ_SHAPES = 6,
    FUZZ_TAGS = 9,
    FUZZ_CUT = 5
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
static const rows_field fuzz_plain_columns[] = {
    {.name = "event", .shape = 1, .key = 0, .kind = ROWS_COLUMN_IDENTITY},
    {.name = "title", .shape = 1, .key = 1, .kind = ROWS_COLUMN_WORDS},
    {.name = "picture", .shape = 1, .key = 2, .kind = ROWS_COLUMN_PICTURE},
    {.name = "text", .shape = 2, .key = 0, .kind = ROWS_COLUMN_WORDS},
};
static const rows_left fuzz_plain_left[] = {
    {.shape = 3, .whole = true}, {.shape = 2, .key = 1}, {.words = " paid", .shape = 2}};
static const rows_table fuzz_plain = {.columns = fuzz_plain_columns, .lists = fuzz_lists, .left = fuzz_plain_left, .shape = 1,
                                      .column_count = 4, .list_count = 1, .left_count = 3};

static unsigned char fuzz_tail[FUZZ_TAIL_BYTES];
static uint16_t fuzz_shape;
static uint32_t fuzz_keys;
static bool fuzz_lost;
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

static core_str_t fuzz_clean(void *context, uint8_t kind, core_str_t text) {
    size_t place = 0;
    require(context == fuzz_words && kind >= ROWS_COLUMN_WORDS && kind <= ROWS_COLUMN_PICTURE);
    while (place < text.len) {
        size_t length = json_utf8_seq_len((const unsigned char *)text.ptr + place, text.len - place);
        require(length > 0);
        place += length;
    }
    if (text.len % FUZZ_CUT == 1) text.len--;
    return text;
}

static bool fuzz_write(const rows_data *data, core_buf_t *json) {
    rows_words words = {.place = fuzz_words, .capacity = sizeof fuzz_words, .shown = fuzz_clean, .context = fuzz_words,
                        .broken = core_str_from_cstr("(broken)")};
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

static void fuzz_unnamed(const rows_data *data) {
    rows_place found = {0};
    uint64_t all = rows_data_rest(data, (rows_place){0, data->bytes}, 2);
    rows_place place = {0};
    while (rows_data_next(data, &place)) require(rows_data_rest(data, place, 2) <= all);
    if (rows_data_unnamed(data, &found)) require(found.start < found.end && found.end <= data->bytes);
}

static void fuzz_check(uint32_t bytes, const rows_table *table) {
    rows_data data;
    core_buf_t json;
    if (!rows_data_open(&data, fuzz_tail, bytes, table)) return;
    fuzz_unnamed(&data);
    if (fuzz_write(&data, &json)) fuzz_parse(&json, fuzz_top_rows(&data));
    else require(table == &fuzz_table || core_buf_overflow(&json));
}

static void fuzz_literal(rows *builder, uint8_t key) {
    static const char *const literals[FUZZ_KEYS] = {"\n", ", ", " paid", " CANCELLED"};
    rows_literal(builder, literals[key]);
    bool named = key < 2 || (key == 2 && fuzz_shape == 2) || fuzz_shape == 3;
    if (!named || fuzz_shape == 0) fuzz_lost = true;
}

static void fuzz_row(uint16_t shape, uint16_t known) {
    fuzz_shape = shape;
    fuzz_keys = 0;
    if (known < 1 || known > 3) fuzz_lost = true;
}

static void fuzz_key(uint8_t key) {
    uint32_t named = fuzz_shape == 1 ? 7u : fuzz_shape == 2 ? 1u : 0u;
    uint32_t bit = 1u << key;
    if (fuzz_shape == 3 || (fuzz_shape == 2 && key == 1)) return;
    if ((named & bit) == 0 || (fuzz_keys & bit) != 0) fuzz_lost = true;
    fuzz_keys |= bit;
}

static uint32_t fuzz_sign(rows *builder, const uint8_t *data, uint8_t key) {
    uint16_t shape = data[0] / FUZZ_TAGS % FUZZ_SHAPES;
    switch (data[0] % FUZZ_TAGS) {
    case 0:
        rows_begin(builder, shape);
        fuzz_row(shape, shape);
        break;
    case 5: rows_unsigned_data(builder, key, (uint64_t)data[0] << (data[0] % 57u)); break;
    case 6: rows_cents(builder, key, -(int64_t)data[0]); break;
    case 7:
        rows_rest(builder, shape, data[0]);
        fuzz_row(ROWS_SHAPE_REST, shape);
        break;
    default: fuzz_literal(builder, key); break;
    }
    return 1;
}

static uint32_t fuzz_cell(rows *builder, const uint8_t *data, uint32_t left) {
    uint8_t key = data[0] / FUZZ_TAGS % FUZZ_KEYS;
    uint32_t length = left - 1 < data[0] % FUZZ_TEXT_MAX ? left - 1 : data[0] % FUZZ_TEXT_MAX;
    core_str_t text = {(const char *)data + 1, length};
    if (data[0] % FUZZ_TAGS != 0 && data[0] % FUZZ_TAGS < 7) fuzz_key(key);
    switch (data[0] % FUZZ_TAGS) {
    case 1: rows_text(builder, key, text); break;
    case 2: rows_text_spaced(builder, key, text); break;
    case 3: rows_text_masked(builder, key, text, ROWS_MASK_QUESTION); break;
    case 4: rows_text_data(builder, key, text); break;
    default: return fuzz_sign(builder, data, key);
    }
    return 1 + length;
}

static uint32_t fuzz_build(const uint8_t *data, uint32_t size) {
    rows builder = {.bytes = fuzz_tail, .capacity = FUZZ_TAIL_BYTES, .data = true};
    rows_place found;
    rows_data opened;
    uint32_t offset = 0;
    fuzz_row(0, 1);
    fuzz_lost = false;
    while (offset < size) offset += fuzz_cell(&builder, data + offset, size - offset);
    bool open = !builder.overflow && rows_data_open(&opened, fuzz_tail, builder.used, &fuzz_plain);
    if (open) require(rows_data_unnamed(&opened, &found) == fuzz_lost);
    return builder.used;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t bytes = size < FUZZ_TAIL_BYTES ? (uint32_t)size : FUZZ_TAIL_BYTES;
    if (bytes > 0) memcpy(fuzz_tail, data, bytes);
    fuzz_check(bytes, &fuzz_table);
    fuzz_check(bytes, &fuzz_plain);
    bytes = fuzz_build(data, bytes);
    fuzz_check(bytes, &fuzz_table);
    fuzz_check(bytes, &fuzz_plain);
    return 0;
}
