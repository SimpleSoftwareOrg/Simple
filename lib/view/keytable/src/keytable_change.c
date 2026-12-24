#include <string.h>

#include "lib/view/keytable/src/keytable_internal.h"

enum { NAME_LETTERS = 26 };

static bool is_name(core_str_t word) {
    static const char signs[] = "abcdefghijklmnopqrstuvwxyz0123456789_";
    if (word.len == 0 || word.len > KEYTABLE_NAME_MAX) return false;
    if (memchr(signs, word.ptr[0], NAME_LETTERS) == NULL) return false;
    for (size_t index = 1; index < word.len; index++) {
        if (memchr(signs, word.ptr[index], sizeof signs - 1u) == NULL) return false;
    }
    return true;
}

static uint32_t find_action(const keytable *table, core_str_t name) {
    uint32_t action = 0;
    while (action < table->count && !core_str_eq(core_str_from_cstr(table->actions[action].name), name)) action++;
    return action;
}

static keytable_rc check_place(const keytable *table, uint32_t action, keytable_key key, uint32_t *which) {
    core_str_t place = keytable_place_of(table, action);
    uint32_t used = 0;
    for (uint32_t other = 0; other < table->count; other++) {
        if (other == action || table->keys[other].code == 0 || !core_str_eq(keytable_place_of(table, other), place)) continue;
        used++;
        if (!keytable_same(table->keys[other], key)) continue;
        *which = other;
        return KEYTABLE_TAKEN;
    }
    return used == KEYTABLE_PLACE_KEYS_MAX ? KEYTABLE_FULL : KEYTABLE_OK;
}

static keytable_rc check_key(const keytable *table, uint32_t action, keytable_key key, uint32_t *which) {
    if (key.code == 0) return KEYTABLE_OK;
    if (keytable_is_kept(key)) return KEYTABLE_KEPT;
    if (table->actions[action].kind == KEYTABLE_FINAL && keytable_is_typed(key)) return KEYTABLE_LETTER;
    return check_place(table, action, key, which);
}

static keytable_rc place_key(keytable *table, uint32_t action, keytable_key key, uint32_t *which) {
    keytable_rc fault = check_key(table, action, key, which);
    if (fault == KEYTABLE_OK) table->keys[action] = key;
    return fault;
}

static keytable_rc add_action(keytable *table, uint32_t *which) {
    const keytable_action *action = &table->actions[table->count];
    core_str_t name = core_str_from_cstr(action->name);
    core_str_t place = core_str_from_cstr(action->place);
    core_str_t text = core_str_from_cstr(action->key);
    keytable_key key = {0};
    keytable_rc fault;
    *which = table->count;
    if (!is_name(name)) return KEYTABLE_NAME;
    if (place.len > 0 && !is_name(place)) return KEYTABLE_PLACE;
    if (action->kind > KEYTABLE_MOVES) return KEYTABLE_KIND;
    if (find_action(table, name) < table->count) return KEYTABLE_TWICE;
    fault = text.len == 0 ? KEYTABLE_OK : keytable_read(text, &key);
    table->count++;
    return fault == KEYTABLE_OK ? place_key(table, *which, key, which) : fault;
}

keytable_rc keytable_start(keytable *table, const keytable_action *actions, uint32_t count, uint32_t *which) {
    keytable_rc fault = count > KEYTABLE_ACTIONS_MAX ? KEYTABLE_MANY : KEYTABLE_OK;
    memset(table, 0, sizeof *table);
    table->actions = actions;
    *which = KEYTABLE_NONE;
    while (fault == KEYTABLE_OK && table->count < count) fault = add_action(table, which);
    if (fault == KEYTABLE_OK) {
        *which = KEYTABLE_NONE;
        memcpy(table->standard, table->keys, sizeof table->standard);
    } else {
        memset(table, 0, sizeof *table);
    }
    return fault;
}

static keytable_rc read_wish(const keytable *table, uint32_t action, core_str_t word, keytable_key *key) {
    *key = (keytable_key){0};
    if (core_str_eq(word, core_str_from_cstr("off"))) return KEYTABLE_OK;
    if (!core_str_eq(word, core_str_from_cstr("standard"))) return keytable_read(word, key);
    *key = table->standard[action];
    return KEYTABLE_OK;
}

static keytable_rc change_one(keytable *table, core_str_t name, core_str_t word, uint32_t *which) {
    uint32_t action = find_action(table, name);
    keytable_key key;
    keytable_rc fault;
    if (action == table->count) return KEYTABLE_UNKNOWN;
    *which = action;
    fault = read_wish(table, action, word, &key);
    return fault == KEYTABLE_OK ? place_key(table, action, key, which) : fault;
}

keytable_rc keytable_change(keytable *table, core_str_t line, uint32_t *which) {
    core_str_t space = core_str_from_cstr(" ");
    core_str_t name;
    core_str_t word;
    *which = KEYTABLE_NONE;
    if (line.len > KEYTABLE_CHANGE_MAX) return KEYTABLE_LONG;
    if (!core_str_split_once(line, space, &word, &line) || !core_str_eq(word, core_str_from_cstr("key"))) return KEYTABLE_WORD;
    if (core_str_eq(line, core_str_from_cstr("standard"))) {
        memcpy(table->keys, table->standard, sizeof table->keys);
        return KEYTABLE_OK;
    }
    if (!core_str_split_once(line, space, &name, &word) || name.len == 0 || word.len == 0) return KEYTABLE_WORD;
    if (core_str_find(word, space) != CORE_NPOS) return KEYTABLE_WORD;
    return change_one(table, name, word, which);
}
