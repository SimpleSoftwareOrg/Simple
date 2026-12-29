#include "systems/posting/shared/posting_keys/posting_keys_store.h"

uint32_t posting_keys_lacking(uint32_t lacking, const uint8_t held[POSTING_KEYS_PLACES]) {
    for (uint32_t index = 0; index < POSTING_KEYS_PLACES; index++) {
        if (held[index] == POSTING_KEYS_THERE) lacking &= ~(UINT32_C(1) << index);
        else if (held[index] != POSTING_KEYS_NOT_KNOWN) lacking |= UINT32_C(1) << index;
    }
    return lacking;
}

bool posting_keys_one_came(uint32_t lacking, const uint8_t held[POSTING_KEYS_PLACES]) {
    for (uint32_t index = 0; index < POSTING_KEYS_PLACES; index++) {
        if (held[index] == POSTING_KEYS_THERE && (lacking >> index & 1u) != 0) return true;
    }
    return false;
}
