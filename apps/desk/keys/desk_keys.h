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

void desk_app_keys_set(desk_app_keys *keys, uint16_t driver_key, bool down);
bool desk_app_keys_any(const desk_app_keys *keys);
uint16_t desk_app_keys_first(const desk_app_keys *keys);

#endif
