#ifndef SYSTEMS_FACTORY_WORK_SCREEN_CATALOG_SCREEN_CATALOG_H
#define SYSTEMS_FACTORY_WORK_SCREEN_CATALOG_SCREEN_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    SCREEN_SCOPE = 2,
    SCREEN_UI_OPENED = SCREEN_SCOPE * EV_SCOPE_KINDS + 0,
    SCREEN_UI_ACTION = SCREEN_SCOPE * EV_SCOPE_KINDS + 1,
    SCREEN_UI_CLOSED = SCREEN_SCOPE * EV_SCOPE_KINDS + 2,
    SCREEN_PRESSED = SCREEN_SCOPE * EV_SCOPE_KINDS + 3,
    SCREEN_UI_VIEWER = SCREEN_SCOPE * EV_SCOPE_KINDS + 4
};

enum { SCREEN_PRESSED_BYTES = 16, SCREEN_BUTTON_ADD = 1, SCREEN_BUTTON_LAST = 1, SCREEN_PRESSED_RESERVED = 7 };

typedef struct screen_pressed {
    uint64_t conn;
    uint8_t button;
    uint8_t reserved[SCREEN_PRESSED_RESERVED];
} screen_pressed;

_Static_assert(sizeof(screen_pressed) == SCREEN_PRESSED_BYTES, "screen.pressed is 16 bytes");

extern const ev_entry screen_pressed_entry;
extern const ev_catalog factory_screen_catalog;

#endif
