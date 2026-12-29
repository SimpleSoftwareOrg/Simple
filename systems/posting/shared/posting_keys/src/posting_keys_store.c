#include "systems/posting/shared/posting_keys/posting_keys_store.h"

uint32_t posting_keys_bit(uint32_t number) {
    return number == 0u || number > POSTING_KEYS_ROWS ? 0u : UINT32_C(1) << (number - 1u);
}

uint32_t posting_keys_of_channel(bool is_bot, bool is_test) {
    if (!is_bot) return 0u;
    return is_test ? POSTING_KEYS_TELEGRAM_BOT_TEST : POSTING_KEYS_TELEGRAM_BOT_LIVE;
}

static bool is_new(const posting_keys_told *told, uint32_t place, uint32_t version) {
    if ((told->lacking & posting_keys_bit(place + 1u)) != 0u) return true;
    return told->version[place] != 0u && told->version[place] != version;
}

uint32_t posting_keys_hear(posting_keys_told *told, const uint8_t held[POSTING_KEYS_PLACES], const uint32_t version[POSTING_KEYS_PLACES]) {
    uint32_t came = 0u;
    for (uint32_t place = 0u; place < POSTING_KEYS_ROWS; place++) {
        const uint32_t bit = posting_keys_bit(place + 1u);
        if (held[place] == POSTING_KEYS_NOT_KNOWN) continue;
        if (held[place] != POSTING_KEYS_THERE) {
            told->lacking |= bit;
            continue;
        }
        if (is_new(told, place, version[place])) came |= bit;
        told->lacking &= ~bit;
        told->version[place] = version[place];
    }
    return came;
}

void posting_keys_refuse(posting_keys_told *told) {
    for (uint32_t number = 1u; number <= POSTING_KEYS_ROWS; number++) told->lacking |= posting_keys_bit(number);
}
