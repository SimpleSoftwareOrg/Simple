#include <stddef.h>
#include <string.h>

#include "lib/view/rows/rows.h"
#include "lib/view/rows/src/rows_internal.h"

enum { ROWS_KEYS_WORDS = 4, ROWS_KEYS_PER_WORD = 64 };
static const uint64_t rows_exact_max = 9007199254740991u;

typedef struct rows_level {
    rows_place place;
    uint32_t cursor;
    uint32_t list;
    uint32_t shape;
    bool inside;
} rows_level;

typedef struct rows_pen {
    const rows_data *data;
    const rows_words *words;
    json_writer_t *writer;
    rows_level levels[ROWS_LEVELS_MAX];
    uint32_t depth;
    bool failed;
} rows_pen;

static bool rows_item_shows(const rows_item *item) {
    return item->tag == ROWS_TAG_SPACED || item->tag == ROWS_TAG_MASKED;
}

static core_str_t rows_shown_text(rows_pen *pen, const rows_item *item) {
    core_str_t given = {(const char *)item->payload, item->length};
    if (!rows_item_shows(item)) return given;
    if (pen->words == NULL || pen->words->place == NULL || pen->words->capacity < item->length) {
        pen->failed = true;
        return (core_str_t){NULL, 0};
    }
    for (uint32_t position = 0; position < item->length; position++) {
        unsigned char shown = rows_item_byte(item, position);
        memcpy(pen->words->place + position, &shown, 1);
    }
    return (core_str_t){pen->words->place, item->length};
}

static void rows_write_words(rows_pen *pen, const rows_item *item) {
    char digits[ROWS_NUMBER_TEXT_BYTES];
    core_str_t text = {digits, 0};
    if (item->payload != NULL) {
        text = rows_shown_text(pen, item);
    } else {
        text.len = rows_number_text(rows_item_number_tag(item), item->value, digits);
    }
    if (pen->words != NULL && pen->words->shown != NULL) text = pen->words->shown(pen->words->context, text);
    json_w_string(pen->writer, text);
}

static bool rows_item_exact(const rows_item *item) {
    bool negative = item->tag == ROWS_TAG_SIGNED && (item->value >> 63u) != 0;
    uint64_t magnitude = negative ? 0u - item->value : item->value;
    return item->tag != ROWS_TAG_CENTS && magnitude <= rows_exact_max;
}

static void rows_write_exact(rows_pen *pen, const rows_item *item) {
    char digits[ROWS_NUMBER_TEXT_BYTES];
    core_str_t text = {digits, 0};
    if (item->payload != NULL) {
        json_w_string(pen->writer, (core_str_t){(const char *)item->payload, item->length});
        return;
    }
    text.len = rows_number_text(rows_item_number_tag(item), item->value, digits);
    if (rows_item_exact(item)) {
        json_w_number_text(pen->writer, text);
    } else {
        json_w_string(pen->writer, text);
    }
}

static void rows_write_cell(rows_pen *pen, const rows_field *column, const rows_item *item) {
    json_w_key(pen->writer, core_str_from_cstr(column->name));
    if (column->kind == ROWS_COLUMN_WORDS) {
        rows_write_words(pen, item);
    } else if (column->kind == ROWS_COLUMN_SWITCH && item->payload == NULL) {
        json_w_bool(pen->writer, item->value != 0);
    } else {
        rows_write_exact(pen, item);
    }
}

static bool rows_key_first(uint64_t seen[ROWS_KEYS_WORDS], uint8_t key) {
    uint64_t bit = (uint64_t)1 << (key % ROWS_KEYS_PER_WORD);
    bool first = (seen[key / ROWS_KEYS_PER_WORD] & bit) == 0;
    seen[key / ROWS_KEYS_PER_WORD] |= bit;
    return first;
}

static void rows_write_cells(rows_pen *pen, rows_place place, uint32_t shape) {
    const rows_data *data = pen->data;
    uint64_t seen[ROWS_KEYS_WORDS] = {0};
    uint32_t offset = place.start + ROWS_ROW_BYTES;
    rows_item item;
    while (offset < place.end && rows_item_read(data->tail, place.end, offset, &item) && item.tag != ROWS_TAG_ROW) {
        uint8_t key = rows_item_key(data->tail + offset);
        const rows_field *column = item.tag == ROWS_TAG_LITERAL ? NULL : rows_column_of(data->table, shape, key);
        if (column != NULL && rows_key_first(seen, key)) rows_write_cell(pen, column, &item);
        offset += item.size;
    }
}

static void rows_enter(rows_pen *pen, rows_place place) {
    uint32_t shape = rows_item_shape(pen->data->tail + place.start);
    if (pen->depth >= ROWS_LEVELS_MAX) {
        pen->failed = true;
        return;
    }
    pen->levels[pen->depth] = (rows_level){.place = place, .cursor = place.start, .shape = shape};
    pen->depth++;
    json_w_begin_object(pen->writer);
    rows_write_cells(pen, place, shape);
}

static void rows_step_inside(rows_pen *pen, rows_level *level) {
    rows_place found = {0};
    uint32_t shape = pen->data->table->lists[level->list].shape;
    if (rows_row_find(pen->data, (rows_place){level->cursor, level->place.end}, shape, &found)) {
        level->cursor = found.end;
        rows_enter(pen, found);
        return;
    }
    json_w_end_array(pen->writer);
    level->inside = false;
    level->list++;
}

static void rows_step(rows_pen *pen) {
    rows_level *level = &pen->levels[pen->depth - 1];
    const rows_table *table = pen->data->table;
    if (level->inside) {
        rows_step_inside(pen, level);
        return;
    }
    while (level->list < table->list_count && table->lists[level->list].parent != level->shape) level->list++;
    if (level->list == table->list_count) {
        json_w_end_object(pen->writer);
        pen->depth--;
        return;
    }
    json_w_key(pen->writer, core_str_from_cstr(table->lists[level->list].name));
    json_w_begin_array(pen->writer);
    level->inside = true;
    level->cursor = level->place.start;
}

bool rows_data_write(const rows_data *data, rows_place place, const rows_words *words, json_writer_t *writer) {
    rows_pen pen = {.data = data, .words = words, .writer = writer};
    if (data == NULL || writer == NULL || !rows_place_good(data, place)) return false;
    rows_enter(&pen, place);
    while (pen.depth > 0 && !pen.failed) rows_step(&pen);
    return !pen.failed && json_w_ok(writer);
}
