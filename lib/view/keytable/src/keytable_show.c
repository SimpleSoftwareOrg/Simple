#include "lib/view/keytable/src/keytable_internal.h"

core_str_t keytable_place_of(const keytable *table, uint32_t action) {
    return core_str_from_cstr(table->actions[action].place);
}

static keytable_row row_of(const keytable *table, uint32_t action) {
    keytable_key key = table->keys[action];
    bool acts = table->actions[action].kind != KEYTABLE_MOVES && key.code != 0;
    bool sure = key.code == KEYTABLE_ENTER || (key.hold & KEYTABLE_CTRL) != 0;
    return (keytable_row){.action = action, .key = key, .standard = table->standard[action], .again = acts && !sure};
}

static bool find_at(const keytable *table, core_str_t place, keytable_key key, keytable_row *row) {
    for (uint32_t action = 0; action < table->count; action++) {
        if (!keytable_same(table->keys[action], key) || !core_str_eq(keytable_place_of(table, action), place)) continue;
        *row = row_of(table, action);
        return true;
    }
    return false;
}

bool keytable_find(const keytable *table, core_str_t panel, keytable_key key, keytable_row *row) {
    *row = (keytable_row){.action = KEYTABLE_NONE};
    if (key.code == 0) return false;
    return find_at(table, panel, key, row) || find_at(table, (core_str_t){0}, key, row);
}

static uint32_t list_place(const keytable *table, core_str_t place, keytable_row *rows, uint32_t count) {
    for (uint32_t action = 0; action < table->count; action++) {
        if (!core_str_eq(keytable_place_of(table, action), place)) continue;
        rows[count] = row_of(table, action);
        count++;
    }
    return count;
}

static bool is_first(const keytable *table, uint32_t action) {
    uint32_t first = 0;
    while (!core_str_eq(keytable_place_of(table, first), keytable_place_of(table, action))) first++;
    return first == action;
}

uint32_t keytable_list(const keytable *table, keytable_row rows[KEYTABLE_ACTIONS_MAX]) {
    uint32_t count = list_place(table, (core_str_t){0}, rows, 0);
    for (uint32_t action = 0; action < table->count; action++) {
        core_str_t place = keytable_place_of(table, action);
        if (place.len > 0 && is_first(table, action)) count = list_place(table, place, rows, count);
    }
    return count;
}

bool keytable_text(const keytable *table, core_str_t panel, uint32_t action, core_buf_t *text) {
    keytable_row row;
    if (action >= table->count) return false;
    if (!keytable_find(table, panel, table->keys[action], &row) || row.action != action) return false;
    if (!keytable_write(row.key, text)) return false;
    if (row.again) core_buf_put_str(text, core_str_from_cstr(" twice"));
    return !core_buf_overflow(text);
}
