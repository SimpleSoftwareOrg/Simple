#ifndef APPS_DESK_KEYS_DESK_KEYS_H
#define APPS_DESK_KEYS_DESK_KEYS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/guestmon/guestmon.h"

enum { DESK_APP_RELEASE_TRIES = 3, DESK_APP_KEY_WORD_BITS = 64, DESK_APP_KEY_WORDS = 2 };

typedef struct desk_app_keys {
    uint64_t words[DESK_APP_KEY_WORDS];
} desk_app_keys;

_Static_assert(GUESTMON_KEY_CODE_MAX <= DESK_APP_KEY_WORDS * DESK_APP_KEY_WORD_BITS, "every key has its bit");

typedef struct desk_release {
    uint16_t code;
    uint8_t pressed;
    uint8_t active;
    uint8_t refused;
    uint8_t tab_left;
    uint8_t moved_away;
} desk_release;

void desk_keys_sent(desk_app_keys *down, desk_release *release, uint16_t code, uint8_t pressed);
void desk_keys_done(desk_app_keys *down, desk_release *release);
void desk_keys_failed(desk_release *release);
__attribute__((warn_unused_result)) uint16_t desk_keys_next(const desk_app_keys *down);
__attribute__((warn_unused_result)) uint16_t desk_keys_release_with(desk_release *release, uint16_t code, bool on_field, uint8_t *pressed);
void desk_app_keys_set(desk_app_keys *keys, uint16_t driver_key, bool down);
__attribute__((warn_unused_result)) bool desk_app_keys_any(const desk_app_keys *keys);
__attribute__((warn_unused_result)) uint16_t desk_app_keys_first(const desk_app_keys *keys);

#endif
