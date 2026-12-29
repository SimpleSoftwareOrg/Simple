#ifndef SYSTEMS_POSTING_SHARED_POSTING_KEYS_POSTING_KEYS_STORE_H
#define SYSTEMS_POSTING_SHARED_POSTING_KEYS_POSTING_KEYS_STORE_H

#include <stdbool.h>
#include <stdint.h>

enum { POSTING_KEYS_PLACES = 32, POSTING_KEYS_NOT_KNOWN = 0, POSTING_KEYS_THERE = 1 };

uint32_t posting_keys_lacking(uint32_t lacking, const uint8_t held[POSTING_KEYS_PLACES]);
bool posting_keys_one_came(uint32_t lacking, const uint8_t held[POSTING_KEYS_PLACES]);

#endif
