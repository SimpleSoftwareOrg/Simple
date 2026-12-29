#include <stddef.h>
#include <string.h>

#include "lib/view/rows/rows.h"
#include "lib/view/rows/src/rows_internal.h"

enum { ROWS_FACT_MAX = 120, ROWS_STATE_MAX = 24 };

bool rows_state_next(core_str_t *left, core_str_t *word) {
    core_str_t rest = {0};
    if (left->len == 0) return false;
    if (!core_str_split_once(*left, core_str_from_cstr(" "), word, &rest)) {
        *word = *left;
        rest = (core_str_t){0};
    }
    *left = rest;
    return true;
}

bool rows_state_known(const rows_field *column, core_str_t word) {
    if (column == NULL || column->states == NULL) return false;
    core_str_t left = core_str_from_cstr(column->states);
    core_str_t one = {0};
    while (rows_state_next(&left, &one)) {
        if (core_str_eq(one, word)) return true;
    }
    return false;
}

static bool rows_states_sound(const char *states) {
    core_str_t left = core_str_from_cstr(states);
    core_str_t word = {0};
    if (left.len == 0 || left.ptr[left.len - 1] == ' ') return false;
    while (rows_state_next(&left, &word)) {
        if (word.len > ROWS_STATE_MAX || !rows_name_sound(word)) return false;
        for (core_str_t rest = left, other = {0}; rows_state_next(&rest, &other);) {
            if (core_str_eq(other, word)) return false;
        }
    }
    return true;
}

static bool rows_fact_said(const char *fact) {
    core_str_t words = core_str_from_cstr(fact);
    if (words.len == 0 || words.len > ROWS_FACT_MAX || words.ptr[words.len - 1] == '.') return false;
    for (size_t position = 0; position < words.len; position++) {
        unsigned char byte = (unsigned char)words.ptr[position];
        if (byte < ROWS_FIRST_PRINTABLE || byte >= ROWS_DELETE_BYTE) return false;
    }
    return true;
}

bool rows_fact_sound(const rows_field *column) {
    if (column->fact == NULL) return column->states == NULL && column->with == NULL;
    if (column->label == NULL || column->words_of != 0 || !rows_fact_said(column->fact)) return false;
    if (column->kind != ROWS_COLUMN_STATE) return column->states == NULL;
    return column->states != NULL && rows_states_sound(column->states);
}

static const rows_list *rows_fact_list(const rows_table *table, uint32_t shape) {
    uint32_t index = 0;
    while (index < table->list_count && table->lists[index].shape != shape) index++;
    return index < table->list_count ? &table->lists[index] : NULL;
}

const rows_field *rows_fact_beside(const rows_table *table, const rows_field *column, core_str_t name) {
    const rows_field *found = rows_table_column(table, column->shape, name);
    const rows_list *list = rows_fact_list(table, column->shape);
    for (uint32_t level = 0; found == NULL && list != NULL && level < ROWS_LEVELS_MAX; level++) {
        found = rows_table_column(table, list->parent, name);
        list = rows_fact_list(table, list->parent);
    }
    return found;
}

bool rows_with_sound(const rows_table *table, const rows_field *column) {
    if (column->with == NULL) return true;
    if (!rows_states_sound(column->with)) return false;
    core_str_t left = core_str_from_cstr(column->with);
    core_str_t name = {0};
    while (rows_state_next(&left, &name)) {
        const rows_field *beside = rows_fact_beside(table, column, name);
        if (beside == NULL || beside == column || beside->fact == NULL) return false;
    }
    return true;
}

static bool rows_fact_timed(uint8_t kind) {
    return kind == ROWS_COLUMN_DAY || kind == ROWS_COLUMN_MOMENT || kind == ROWS_COLUMN_CLOCK;
}

static bool rows_fact_number(const rows_words *words, uint8_t kind, const rows_item *item, json_writer_t *writer) {
    char digits[ROWS_NUMBER_TEXT_BYTES];
    int64_t value = 0;
    if (!rows_item_exact(item)) return false;
    memcpy(&value, &item->value, sizeof value);
    if (!rows_fact_timed(kind) || words->plain == NULL) {
        uint8_t tag = value < 0 && rows_item_number_tag(item) != ROWS_TAG_UNSIGNED ? ROWS_TAG_SIGNED : ROWS_TAG_UNSIGNED;
        json_w_number_text(writer, (core_str_t){digits, rows_number_text(tag, item->value, digits)});
        return true;
    }
    core_str_t written = words->plain(words->context, kind, value);
    if (written.len > 0) json_w_string(writer, written);
    return written.len > 0;
}

bool rows_fact_write(const rows_words *words, const rows_field *column, const rows_item *item, json_writer_t *writer) {
    if (column->kind != ROWS_COLUMN_STATE) return rows_fact_number(words, column->kind, item, writer);
    core_str_t word = {(const char *)item->payload, item->length};
    if (!rows_state_known(column, word)) return false;
    json_w_string(writer, word);
    return true;
}
