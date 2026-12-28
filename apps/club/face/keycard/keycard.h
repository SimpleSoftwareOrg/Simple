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

enum {
    KEYCARD_SHAPE_OUTER = 1,
    KEYCARD_SHAPE_NEED = 2,
    KEYCARD_SHAPE_CALM = 3,
    KEYCARD_SHAPE_UNLOCK = 4,
    KEYCARD_SHAPE_ADD = 5,
    KEYCARD_SHAPE_THERE = KEYCARD_SHAPE_ADD + KEYCARD_KEYS,
    KEYCARD_SHAPE_GONE = KEYCARD_SHAPE_THERE + KEYCARD_KEYS,
    KEYCARD_SHAPE_BARE = KEYCARD_SHAPE_GONE + KEYCARD_KEYS,
    KEYCARD_SHAPE_STILL = KEYCARD_SHAPE_BARE + 1,
    KEYCARD_SHAPE_CALM_BARE = KEYCARD_SHAPE_STILL + KEYCARD_KEYS
};

typedef struct keycard_ask {
    keycard_state state;
    keycard_held held[KEYCARD_KEYS];
    bool used[KEYCARD_KEYS];
    bool only_when_used;
    bool linked;
    uint8_t reserved[3];
} keycard_ask;

extern const rows_table keycard_table;

void keycard_fill(rows *builder, const keycard_ask *ask);

#endif
