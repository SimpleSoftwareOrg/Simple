#include "apps/desk/keys/desk_keys.h"

#include <stddef.h>

void desk_app_keys_set(desk_app_keys *keys, uint16_t driver_key, bool down) {
    if (driver_key == 0u || driver_key > GUESTMON_KEY_CODE_MAX) return;
    uint32_t place = driver_key - 1u;
    uint64_t bit = UINT64_C(1) << (place % DESK_APP_KEY_WORD_BITS);
    if (down) keys->words[place / DESK_APP_KEY_WORD_BITS] |= bit;
    else keys->words[place / DESK_APP_KEY_WORD_BITS] &= ~bit;
}
uint16_t desk_app_keys_first(const desk_app_keys *keys) {
    for (uint16_t code = 1u; code <= GUESTMON_KEY_CODE_MAX; code++) {
        uint32_t place = code - 1u;
        uint64_t word = keys->words[place / DESK_APP_KEY_WORD_BITS];
        if ((word & (UINT64_C(1) << (place % DESK_APP_KEY_WORD_BITS))) != 0u) return code;
    }
    return 0u;
}
bool desk_app_keys_any(const desk_app_keys *keys) {
    return desk_app_keys_first(keys) != 0u;
}

void desk_keys_sent(desk_app_keys *down, desk_release *release, uint16_t code, uint8_t pressed) {
    release->code = code;
    release->pressed = pressed;
    if (pressed == 0u) return;
    if (code == GUESTMON_KEY_SPACE) release->tab_left = 0u;
    desk_app_keys_set(down, code, true);
}

static void desk_keys_answered(desk_release *release) {
    release->active = 0u;
    release->code = 0u;
    release->pressed = 0u;
}

static void desk_keys_released(desk_release *release) {
    bool tab = release->code == GUESTMON_KEY_TAB;
    bool pressed = release->pressed != 0u;
    if (tab && pressed) release->tab_left = 1u;
    if (!tab || pressed) release->refused = 0u;
}

void desk_keys_done(desk_app_keys *down, desk_release *release, uint8_t *pending) {
    bool pressed = release->pressed != 0u;
    if (!pressed) desk_app_keys_set(down, release->code, false);
    if (!pressed && release->code == GUESTMON_KEY_SPACE) release->tab_left = 0u;
    if (release->active != 0u) desk_keys_released(release);
    desk_keys_answered(release);
    if (!desk_app_keys_any(down)) *pending = 0u;
}

void desk_keys_failed(desk_release *release) {
    if (release->active != 0u && release->refused < DESK_APP_RELEASE_TRIES) release->refused++;
    desk_keys_answered(release);
}

void desk_keys_stop(const desk_app_keys *down, uint8_t *pending) {
    if (desk_app_keys_any(down)) *pending = 1u;
}

void desk_keys_assume_held(desk_app_keys *down) {
    static const uint16_t codes[5] = {GUESTMON_KEY_SHIFT, GUESTMON_KEY_CTRL, GUESTMON_KEY_ALT, GUESTMON_KEY_ALT_RIGHT,
                                      GUESTMON_KEY_SPACE};
    for (size_t index = 0u; index < sizeof codes / sizeof codes[0]; index++) desk_app_keys_set(down, codes[index], true);
}

uint16_t desk_keys_to_release(const desk_app_keys *down, uint8_t *pending) {
    desk_app_keys rest = *down;
    desk_app_keys_set(&rest, GUESTMON_KEY_SPACE, false);
    uint16_t code = desk_app_keys_first(&rest);
    if (code == 0u) code = desk_app_keys_first(down);
    if (code == 0u) *pending = 0u;
    return *pending != 0u ? code : 0u;
}

uint16_t desk_keys_release_with(desk_release *release, uint16_t code, bool on_field, uint8_t *pressed) {
    bool leave = code == GUESTMON_KEY_SPACE && !on_field && release->tab_left == 0u;
    release->active = 1u;
    *pressed = leave ? 1u : 0u;
    return leave ? GUESTMON_KEY_TAB : code;
}
