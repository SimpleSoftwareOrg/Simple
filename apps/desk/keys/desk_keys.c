#include "apps/desk/keys/desk_keys.h"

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
