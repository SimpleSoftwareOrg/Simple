#include <stddef.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/rows/rows.h"
#include "lib/view/rows/src/rows_internal.h"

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
    const rows_bound *bound;
    json_writer_t *writer;
    rows_level levels[ROWS_LEVELS_MAX];
    uint32_t depth;
    bool failed;
} rows_pen;

bool rows_letters_good(core_str_t text) {
    size_t place = 0;
    if (text.ptr == NULL) return text.len == 0;
    while (place < text.len) {
        size_t length = json_utf8_seq_len((const unsigned char *)text.ptr + place, text.len - place);
        if (length == 0) return false;
        place += length;
    }
    return true;
}

static bool rows_words_good(const rows_words *words) {
    if (words == NULL || words->place == NULL || words->shown == NULL) return false;
    return words->broken.len > 0 && rows_letters_good(words->broken);
}

static core_str_t rows_masked_text(rows_pen *pen, const rows_item *item) {
    if (item->tag != ROWS_TAG_SPACED && item->tag != ROWS_TAG_MASKED) return (core_str_t){(const char *)item->payload, item->length};
    if (pen->words->capacity < item->length) {
        pen->failed = true;
        return (core_str_t){NULL, 0};
    }
    for (uint32_t position = 0; position < item->length; position++) {
        unsigned char shown = rows_item_byte(item, position);
        memcpy(pen->words->place + position, &shown, 1);
    }
    return (core_str_t){pen->words->place, item->length};
}

static void rows_write_led(rows_pen *pen, const rows_field *column, core_str_t link) {
    core_str_t place = rows_link_sound(link) ? pen->words->led(pen->words->context, link) : (core_str_t){0};
    if (column->fact != NULL && place.len == 0) json_w_null(pen->writer);
    else json_w_string(pen->writer, place.len > 0 && rows_letters_good(place) ? place : pen->words->broken);
}

static rows_words_fn rows_cleaner_for(const rows_words *words, const rows_field *column) {
    if (column->whole != 0 && words->shown_whole != NULL) return words->shown_whole;
    return words->shown;
}

static void rows_write_clean(rows_pen *pen, const rows_field *column, core_str_t text, core_str_t raw) {
    core_str_t clean = pen->words->broken;
    rows_words_fn cleaner = rows_cleaner_for(pen->words, column);
    if (rows_letters_good(text)) clean = cleaner(pen->words->context, column->kind, text);
    else if (cleaner == pen->words->shown_whole) (void)cleaner(pen->words->context, column->kind, text);
    bool kept = rows_letters_good(clean) && (column->kind == ROWS_COLUMN_WORDS || core_str_eq(clean, raw));
    if (column->kind == ROWS_COLUMN_LINK) kept = kept && rows_link_sound(raw);
    json_w_string(pen->writer, kept ? clean : pen->words->broken);
}

static void rows_write_number(rows_pen *pen, const rows_field *column, const rows_item *item) {
    char digits[ROWS_NUMBER_TEXT_BYTES];
    core_str_t text = {digits, rows_number_text(rows_item_number_tag(item), item->value, digits)};
    if (column->kind == ROWS_COLUMN_SWITCH) {
        json_w_bool(pen->writer, item->value != 0);
    } else if (column->kind >= ROWS_COLUMN_NUMBER) {
        rows_kind_write(pen->words, column->kind, item, pen->writer);
    } else if (column->kind != ROWS_COLUMN_WORDS && rows_item_number_tag(item) != ROWS_TAG_CENTS && rows_item_exact(item)) {
        json_w_number_text(pen->writer, text);
    } else {
        rows_write_clean(pen, column, text, text);
    }
}

static void rows_write_cell(rows_pen *pen, const rows_field *column, const rows_item *item) {
    json_w_key(pen->writer, core_str_from_cstr(column->name));
    if (!rows_kind_takes(column->kind, item)) {
        pen->failed = true;
    } else if (column->fact != NULL && column->kind >= ROWS_COLUMN_NUMBER && column->kind <= ROWS_COLUMN_STATE) {
        pen->failed = !rows_fact_write(pen->words, column, item, pen->writer) || pen->failed;
    } else if (item->payload == NULL) {
        rows_write_number(pen, column, item);
    } else {
        core_str_t raw = {(const char *)item->payload, item->length};
        if (column->kind == ROWS_COLUMN_LINK && pen->words->led != NULL) rows_write_led(pen, column, raw);
        else rows_write_clean(pen, column, rows_masked_text(pen, item), raw);
    }
}

bool rows_key_first(uint64_t seen[ROWS_KEYS_WORDS], uint8_t key) {
    uint64_t bit = (uint64_t)1 << (key % ROWS_KEYS_PER_WORD);
    bool first = (seen[key / ROWS_KEYS_PER_WORD] & bit) == 0;
    seen[key / ROWS_KEYS_PER_WORD] |= bit;
    return first;
}

static void rows_write_unknown(rows_pen *pen, uint32_t shape, uint64_t seen[ROWS_KEYS_WORDS]) {
    const rows_table *table = pen->data->table;
    for (uint32_t index = 0; index < table->column_count; index++) {
        const rows_field *column = &table->columns[index];
        if (column->fact == NULL || column->shape != shape || !rows_bound_column(table, pen->bound, column)) continue;
        if (!rows_key_first(seen, column->key)) continue;
        json_w_key(pen->writer, core_str_from_cstr(column->name));
        json_w_null(pen->writer);
    }
}

static void rows_write_cells(rows_pen *pen, rows_place place, uint32_t shape) {
    const rows_data *data = pen->data;
    uint64_t seen[ROWS_KEYS_WORDS] = {0};
    uint32_t offset = place.start + ROWS_ROW_BYTES;
    rows_item item;
    while (offset < place.end && rows_item_read(data->tail, place.end, offset, &item) && item.tag != ROWS_TAG_ROW) {
        uint8_t key = rows_item_key(data->tail + offset);
        const rows_field *column = item.tag == ROWS_TAG_LITERAL ? NULL : rows_column_of(data->table, shape, key);
        bool written = column != NULL && rows_key_first(seen, key) && rows_bound_column(data->table, pen->bound, column);
        if (written) rows_write_cell(pen, column, &item);
        offset += item.size;
    }
    rows_write_unknown(pen, shape, seen);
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

static bool rows_list_written(const rows_pen *pen, const rows_level *level) {
    const rows_list *list = &pen->data->table->lists[level->list];
    return list->parent == level->shape && rows_bound_list(pen->data->table, pen->bound, list);
}

static void rows_step(rows_pen *pen) {
    rows_level *level = &pen->levels[pen->depth - 1];
    const rows_table *table = pen->data->table;
    if (level->inside) {
        rows_step_inside(pen, level);
        return;
    }
    while (level->list < table->list_count && !rows_list_written(pen, level)) level->list++;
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
    rows_order order = {.data = data, .words = words};
    return rows_write_place(&order, place, writer);
}

bool rows_write_place(const rows_order *order, rows_place place, json_writer_t *writer) {
    rows_pen pen = {.data = order->data, .words = order->words, .bound = order->bound, .writer = writer};
    if (order->data == NULL || writer == NULL || !rows_words_good(order->words) || !rows_place_good(order->data, place)) return false;
    rows_enter(&pen, place);
    while (pen.depth > 0 && !pen.failed) rows_step(&pen);
    return !pen.failed && json_w_ok(writer);
}
