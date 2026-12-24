#include "lib/view/keytable/tests/keytable_kit.h"

#include <string.h>

enum { TEXT_BYTES = 64 };

const keytable_action keytable_kit_actions[KEYTABLE_KIT_ACTIONS] = {
    [FIND] = {"find", NULL, "Ctrl+K", KEYTABLE_MOVES},
    [FRESH] = {"fresh", "", "N", KEYTABLE_ACTS},
    [NEXT] = {"next", "runs", "J", KEYTABLE_MOVES},
    [OPEN_IT] = {"open_it", "asks", "O", KEYTABLE_MOVES},
    [APPROVE] = {"approve", "asks", "Enter", KEYTABLE_FINAL},
    [SEND_BACK] = {"send_back", "asks", "B", KEYTABLE_ACTS},
    [DISCARD] = {"discard", "runs", "Ctrl+Delete", KEYTABLE_FINAL},
    [STOP] = {"stop", "", "", KEYTABLE_FINAL},
};

const keytable *keytable_kit_start(keytable *table) {
    uint32_t which = 0;
    memset(table, 0xa5, sizeof *table);
    return keytable_start(table, keytable_kit_actions, KEYTABLE_KIT_ACTIONS, &which) == KEYTABLE_OK && which == KEYTABLE_NONE ? table : NULL;
}

keytable_rc keytable_kit_change(keytable *table, const char *line, uint32_t *which) {
    *which = UINT32_MAX;
    return keytable_change(table, core_str_from_cstr(line), which);
}

keytable_key keytable_kit_key(const char *text) {
    keytable_key key;
    return keytable_read(core_str_from_cstr(text), &key) == KEYTABLE_OK ? key : (keytable_key){0};
}

const char *keytable_kit_write(keytable_key key) {
    static char bytes[TEXT_BYTES];
    core_buf_t text;
    return core_buf_init(&text, bytes, sizeof bytes) && keytable_write(key, &text) ? core_buf_cstr(&text) : "none";
}

const char *keytable_kit_text(const keytable *table, const char *panel, uint32_t action) {
    static char bytes[TEXT_BYTES];
    core_buf_t text;
    if (!core_buf_init(&text, bytes, sizeof bytes)) return "no room";
    return keytable_text(table, core_str_from_cstr(panel), action, &text) ? core_buf_cstr(&text) : "none";
}

bool keytable_kit_is_standard(const keytable *table) {
    return memcmp(table->keys, table->standard, sizeof table->keys) == 0;
}
