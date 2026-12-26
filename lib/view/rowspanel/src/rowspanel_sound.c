#include "lib/view/rowspanel/src/rowspanel_internal.h"

static bool sound_name(core_str_t name) {
    if (name.len == 0 || name.len > ROWSPANEL_NAME_MAX) return false;
    for (size_t place = 0; place < name.len; place++) {
        unsigned char sign = ((const unsigned char *)name.ptr)[place];
        bool letter = (sign >= 'a' && sign <= 'z') || (sign >= '0' && sign <= '9');
        if (!letter && sign != '.' && sign != '_') return false;
    }
    return true;
}

static bool sound_key(core_str_t key) {
    if (key.len == 0 || key.len > ROWSPANEL_NAME_MAX) return false;
    for (size_t place = 0; place < key.len; place++) {
        unsigned char sign = ((const unsigned char *)key.ptr)[place];
        if (sign <= ' ' || sign > '~' || sign == '"' || sign == '\\') return false;
    }
    return true;
}

static bool sound_unique(const rowspanel_list *list, uint32_t index) {
    core_str_t key = list->rows[index].key;
    for (uint32_t prior = 0; prior < index; prior++) {
        if (core_str_eq(list->rows[prior].key, key)) return false;
    }
    return true;
}

static bool sound_row(const rowspanel_list *list, uint32_t index) {
    const uint32_t all = ROWSPANEL_HAS_COUNT | ROWSPANEL_HAS_SHARE | ROWSPANEL_HAS_DUE;
    const rowspanel_row *row = &list->rows[index];
    if (row->state >= ROWSPANEL_STATES || row->has > all || !sound_key(row->key)) return false;
    if (!sound_unique(list, index)) return false;
    return !rowspanel_look_of(list, row->state).needs_word || rowspanel_label(list, row).len > 0;
}

static bool sound_rows(const rowspanel_list *list) {
    if (list->total < list->row_count || (list->row_count > 0 && list->rows == NULL)) return false;
    for (uint32_t index = 0; index < list->row_count; index++) {
        if (!sound_row(list, index)) return false;
    }
    return true;
}

static bool sound_columns(const rowspanel_list *list) {
    uint32_t seen = 0;
    if (list->form != ROWSPANEL_TABLE) return list->column_count == 0;
    if (list->column_count == 0 || list->column_count > ROWSPANEL_COLUMNS_MAX || list->columns == NULL) return false;
    for (uint32_t index = 0; index < list->column_count; index++) {
        const rowspanel_column *column = &list->columns[index];
        if (column->field > ROWSPANEL_COUNT || column->title.len == 0 || (seen >> column->field & 1u) != 0) return false;
        seen |= 1u << column->field;
    }
    return true;
}

static bool sound_more(core_str_t more) {
    uint32_t places = 0;
    for (size_t place = 0; place < more.len; place++) places += more.ptr[place] == '#' ? 1 : 0;
    return places == 1 && more.len <= ROWSPANEL_NAME_MAX;
}

static bool sound_actions(const rowspanel_list *list) {
    if (list->form != ROWSPANEL_LINE && (!sound_name(list->all) || !sound_more(list->more))) return false;
    return list->open.len == 0 || (sound_name(list->open) && list->form != ROWSPANEL_TABLE);
}

bool rowspanel_sound(const rowspanel_list *list) {
    if (list->form > ROWSPANEL_TABLE || list->thing > ROWSPANEL_FOLDER) return false;
    if (list->title.len == 0 || list->says.len == 0 || list->empty.len == 0 || list->unknown.len == 0) return false;
    return sound_actions(list) && sound_columns(list) && sound_rows(list);
}
