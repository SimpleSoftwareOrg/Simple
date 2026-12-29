#ifndef LIB_VIEW_KEYTABLE_KEYTABLE_H
#define LIB_VIEW_KEYTABLE_KEYTABLE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    KEYTABLE_CHANGE_MAX = 96,
    KEYTABLE_NAME_MAX = 24,
    KEYTABLE_PLACE_KEYS_MAX = 32,
    KEYTABLE_ACTIONS_MAX = 256,
    KEYTABLE_NONE = KEYTABLE_ACTIONS_MAX
};

typedef enum {
    KEYTABLE_OK = 0,
    KEYTABLE_LONG,
    KEYTABLE_WORD,
    KEYTABLE_UNKNOWN,
    KEYTABLE_KEY,
    KEYTABLE_SIGN,
    KEYTABLE_KEPT,
    KEYTABLE_LETTER,
    KEYTABLE_TAKEN,
    KEYTABLE_FULL,
    KEYTABLE_MANY,
    KEYTABLE_NAME,
    KEYTABLE_PLACE,
    KEYTABLE_KIND,
    KEYTABLE_TWICE
} keytable_rc;

typedef enum { KEYTABLE_FINAL = 0, KEYTABLE_ACTS, KEYTABLE_MOVES } keytable_kind;

typedef enum { KEYTABLE_CTRL = 1, KEYTABLE_ALT = 2, KEYTABLE_SHIFT = 4 } keytable_hold;

typedef enum {
    KEYTABLE_ENTER = 128,
    KEYTABLE_ESCAPE,
    KEYTABLE_TAB,
    KEYTABLE_SPACE,
    KEYTABLE_BACKSPACE,
    KEYTABLE_DELETE,
    KEYTABLE_INSERT,
    KEYTABLE_HOME,
    KEYTABLE_END,
    KEYTABLE_PAGE_UP,
    KEYTABLE_PAGE_DOWN,
    KEYTABLE_UP,
    KEYTABLE_DOWN,
    KEYTABLE_LEFT,
    KEYTABLE_RIGHT,
    KEYTABLE_F1,
    KEYTABLE_F4 = KEYTABLE_F1 + 3,
    KEYTABLE_F11 = KEYTABLE_F1 + 10,
    KEYTABLE_F12
} keytable_code;

typedef struct keytable_key {
    uint8_t hold;
    uint8_t code;
} keytable_key;

typedef struct keytable_action {
    const char *name;
    const char *place;
    const char *key;
    uint64_t kind;
} keytable_action;

typedef struct keytable {
    const keytable_action *actions;
    uint32_t count;
    keytable_key standard[KEYTABLE_ACTIONS_MAX];
    keytable_key keys[KEYTABLE_ACTIONS_MAX];
    uint8_t reserved[4];
} keytable;

typedef struct keytable_row {
    uint32_t action;
    keytable_key key;
    keytable_key standard;
    bool again;
    uint8_t reserved[3];
} keytable_row;

__attribute__((warn_unused_result)) keytable_rc keytable_read(core_str_t text, keytable_key *key);
__attribute__((warn_unused_result)) bool keytable_write(keytable_key key, core_buf_t *text);

__attribute__((warn_unused_result)) keytable_rc keytable_start(keytable *table, const keytable_action *actions, uint32_t count, uint32_t *which);
__attribute__((warn_unused_result)) keytable_rc keytable_change(keytable *table, core_str_t line, uint32_t *which);

__attribute__((warn_unused_result)) bool keytable_find(const keytable *table, core_str_t panel, keytable_key key, keytable_row *row);
__attribute__((warn_unused_result)) uint32_t keytable_list(const keytable *table, keytable_row rows[KEYTABLE_ACTIONS_MAX]);
__attribute__((warn_unused_result)) bool keytable_text(const keytable *table, core_str_t panel, uint32_t action, core_buf_t *text);

#endif
