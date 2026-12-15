#ifndef SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_KEEP_TESTS_KNOWHOW_KEEP_KIT_H
#define SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_KEEP_TESTS_KNOWHOW_KEEP_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

enum { KIT_PAYLOAD_BYTES = 61440 };

extern const int64_t knowhow_kit_time_us;

typedef struct knowhow_kit_article {
    uint32_t article;
    uint32_t version;
    uint32_t editor;
    uint16_t category;
    uint8_t access;
    uint8_t flags;
    const char *texts[KNOWHOW_KEEP_PARTS];
} knowhow_kit_article;

uint32_t knowhow_kit_payload(const knowhow_kit_article *spec, unsigned char *payload, uint32_t cap);
void knowhow_kit_fold(knowhow_keep_state *state, uint16_t kind, const void *payload, uint32_t bytes);
void knowhow_kit_set(knowhow_keep_state *state, const knowhow_kit_article *spec);
void knowhow_kit_stored(knowhow_keep_state *state, uint32_t article, uint32_t version, uint32_t bytes);
void knowhow_kit_started(knowhow_keep_state *state, uint64_t starts);
void knowhow_kit_at(int64_t time_us);
void knowhow_kit_hash(uint32_t article, uint32_t version, uint8_t *hash);
bool knowhow_kit_sound(const knowhow_keep_state *state);

#endif
