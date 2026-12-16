#ifndef SYSTEMS_HOUSE_CASES_CASES_MEDIA_TESTS_CASES_MEDIA_KIT_H
#define SYSTEMS_HOUSE_CASES_CASES_MEDIA_TESTS_CASES_MEDIA_KIT_H

#include <stdint.h>

#include "systems/house/cases/cases_media/cases_media.h"

enum { MEDIA_KIT_EDITOR = 9, MEDIA_KIT_TIME_US = 1000 };

typedef struct media_kit_item {
    uint32_t media;
    uint32_t owner;
    uint8_t owner_kind;
    uint8_t parts;
    uint8_t seed;
    uint8_t type;
} media_kit_item;

void media_kit_hash(uint8_t hash[CASES_HASH_BYTES], uint8_t seed, uint32_t part);
void media_kit_fold(cases_media_state *state, uint16_t kind, const void *payload, uint32_t bytes);
void media_kit_store(cases_media_state *state, const media_kit_item *item);
void media_kit_erase(cases_media_state *state, uint8_t target_kind, uint32_t target);
void media_kit_remove(cases_media_state *state, uint32_t media, uint32_t article);
uint32_t media_kit_fate(const cases_media_state *state, uint8_t seed, uint32_t part);

#endif
