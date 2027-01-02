#include <stddef.h>

#include "lib/view/rows/rows.h"
#include "lib/view/rows/src/rows_internal.h"

enum { ROWS_LABEL_MAX = 40 };

static bool rows_label_sound(const char *label) {
    core_str_t words = core_str_from_cstr(label);
    if (words.len == 0 || words.len > ROWS_LABEL_MAX || !rows_letters_good(words)) return false;
    for (size_t position = 0; position < words.len; position++) {
        unsigned char byte = (unsigned char)words.ptr[position];
        if (byte < ROWS_FIRST_PRINTABLE || byte == ROWS_DELETE_BYTE) return false;
    }
    return true;
}

static bool rows_field_told(const rows_field *column) {
    if (!rows_label_sound(column->label)) return false;
    if (column->rank < ROWS_RANK_ALWAYS || column->rank > ROWS_RANK_THING) return false;
    return column->class >= ROWS_CLASS_OPEN && column->class <= ROWS_CLASS_SIGNIN;
}

static bool rows_field_untold(const rows_field *column) {
    return column->label == NULL && column->rank == 0 && column->class == 0;
}

static bool rows_field_whole_sound(const rows_field *column) {
    if (column->whole > 1) return false;
    return column->whole == 0 || (column->kind == ROWS_COLUMN_WORDS && column->words_of == 0);
}

static bool rows_field_kind_fits(const rows_field *column) {
    static const uint8_t kinds[] = {0, ROWS_COLUMN_WORDS, ROWS_COLUMN_MONEY, ROWS_COLUMN_STATE, ROWS_COLUMN_SWITCH, ROWS_COLUMN_NUMBER};
    if (column->field >= sizeof kinds / sizeof kinds[0] || column->kind != kinds[column->field]) return false;
    if (column->field == ROWS_FIELD_WORDS) return column->words_of == 0 && column->whole == 0;
    return column->field != ROWS_FIELD_CHOICE || column->states != NULL;
}

static bool rows_field_edit_sound(const rows_field *column) {
    if (column->field == ROWS_FIELD_NONE) return column->field_bytes == 0;
    if (!rows_field_kind_fits(column)) return false;
    if (column->field == ROWS_FIELD_WORDS) return column->field_bytes > 0 && column->field_bytes <= ROWS_FIELD_WORDS_MAX;
    return column->field_bytes == 0;
}

static bool rows_field_link_sound(const rows_field *column) {
    if (column->thing == NULL) return true;
    return column->kind == ROWS_COLUMN_LINK && rows_name_sound(core_str_from_cstr(column->thing));
}

bool rows_field_sound(const rows_field *column) {
    if (!rows_field_whole_sound(column) || !rows_field_edit_sound(column) || !rows_fact_sound(column)) return false;
    if (!rows_field_link_sound(column)) return false;
    if (column->kind < ROWS_COLUMN_WORDS || column->kind > ROWS_COLUMN_LINK) return false;
    if (rows_field_told(column)) return true;
    return column->kind <= ROWS_COLUMN_SWITCH && rows_field_untold(column);
}

bool rows_table_facts(const rows_table *table) {
    if (!rows_table_told(table)) return false;
    for (uint32_t index = 0; index < table->column_count; index++) {
        if (table->columns[index].fact == NULL) return false;
    }
    return true;
}

bool rows_table_told(const rows_table *table) {
    if (!rows_table_sound(table)) return false;
    for (uint32_t index = 0; index < table->column_count; index++) {
        if (!rows_field_told(&table->columns[index])) return false;
    }
    return true;
}
