#include "systems/posting/shared/posting_keys/posting_keys_store.h"

uint32_t posting_keys_lacking(uint32_t lacking, const channels_store_seen *event) {
    if (event->state == CHANNELS_STORE_REFUSES) return UINT32_MAX;
    for (uint32_t index = 0; index < CHANNELS_KEYS_MAX; index++) {
        if (event->held[index] == CHANNELS_STORE_KEY_THERE) lacking &= ~(UINT32_C(1) << index);
        else if (event->held[index] != CHANNELS_STORE_KEY_NOT_KNOWN) lacking |= UINT32_C(1) << index;
    }
    return lacking;
}

bool posting_keys_one_came(uint32_t lacking, const channels_store_seen *event) {
    for (uint32_t index = 0; index < CHANNELS_KEYS_MAX; index++) {
        if (event->held[index] == CHANNELS_STORE_KEY_THERE && (lacking >> index & 1u) != 0) return true;
    }
    return false;
}
