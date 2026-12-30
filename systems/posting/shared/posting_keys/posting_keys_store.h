#ifndef SYSTEMS_POSTING_SHARED_POSTING_KEYS_POSTING_KEYS_STORE_H
#define SYSTEMS_POSTING_SHARED_POSTING_KEYS_POSTING_KEYS_STORE_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/shared/posting_keys/posting_keys.h"

enum { POSTING_KEYS_PLACES = 32, POSTING_KEYS_NOT_KNOWN = 0, POSTING_KEYS_THERE = 1 };

typedef struct posting_keys_told {
    uint32_t lacking;
    uint32_t version[POSTING_KEYS_ROWS];
} posting_keys_told;

__attribute__((warn_unused_result)) uint32_t posting_keys_bit(uint32_t number);
__attribute__((warn_unused_result)) uint32_t posting_keys_of_channel(bool is_bot, bool is_test);
__attribute__((warn_unused_result)) uint32_t posting_keys_hear(posting_keys_told *told, const uint8_t held[POSTING_KEYS_PLACES],
                                                               const uint32_t version[POSTING_KEYS_PLACES]);
void posting_keys_refuse(posting_keys_told *told);

#endif
