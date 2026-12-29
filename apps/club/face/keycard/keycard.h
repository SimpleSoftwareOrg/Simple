#ifndef APPS_CLUB_FACE_KEYCARD_KEYCARD_H
#define APPS_CLUB_FACE_KEYCARD_KEYCARD_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/rows/rows.h"

enum { KEYCARD_KEYS = 3 };

typedef enum keycard_state {
    KEYCARD_NOT_KNOWN = 0,
    KEYCARD_OPEN = 1,
    KEYCARD_LOCKED = 2,
    KEYCARD_AWAY = 3,
    KEYCARD_REFUSES = 4
} keycard_state;

typedef enum keycard_held {
    KEYCARD_HELD_NOT_KNOWN = 0,
    KEYCARD_HELD_THERE = 1,
    KEYCARD_HELD_MISSING = 2,
    KEYCARD_HELD_UNUSABLE = 3,
    KEYCARD_HELD_REFUSED = 4
} keycard_held;

typedef enum keycard_off {
    KEYCARD_OFF_NONE = 0,
    KEYCARD_OFF_SOME = 1,
    KEYCARD_OFF_ALL = 2
} keycard_off;

enum { KEYCARD_SHAPE_CARD = 1 };

typedef enum keycard_show {
    KEYCARD_SHOW_WRONG = 0,
    KEYCARD_SHOW_FINE = 1,
    KEYCARD_SHOW_NOW = 2,
    KEYCARD_SHOWS = 3
} keycard_show;

enum { KEYCARD_GO_NOWHERE = 0, KEYCARD_GO_UNLOCK = 1, KEYCARD_GO_KEYS = 2, KEYCARD_GO_KEY = 3 };

typedef struct keycard_ask {
    keycard_state state;
    keycard_held held[KEYCARD_KEYS];
    const char *entries[KEYCARD_KEYS];
    bool used[KEYCARD_KEYS];
    keycard_off off[KEYCARD_KEYS];
    keycard_show show;
    bool linked;
    uint8_t reserved[3];
    uint32_t late_limit_s;
} keycard_ask;

extern const rows_table keycard_table;

__attribute__((warn_unused_result)) bool keycard_shows(const keycard_ask *ask, keycard_show show);
__attribute__((warn_unused_result)) uint32_t keycard_go(const keycard_ask *ask);
__attribute__((warn_unused_result)) bool keycard_adds(const keycard_ask *ask, uint32_t key);
void keycard_fill(rows *builder, const keycard_ask *ask);

#endif
