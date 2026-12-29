#ifndef SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_STORE_TESTS_KNOWHOW_STORE_KIT_H
#define SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_STORE_TESTS_KNOWHOW_STORE_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/house/knowhow/knowhow_keep/tests/knowhow_keep_kit.h"
#include "systems/house/knowhow/knowhow_store/knowhow_store.h"

void store_kit_fold(knowhow_store_state *state, uint16_t kind, const void *payload, uint32_t bytes);
void store_kit_set(knowhow_store_state *state, uint32_t article, uint32_t version, const char *body);
void store_kit_stored(knowhow_store_state *state, uint32_t article, uint32_t version, uint32_t bytes);
__attribute__((warn_unused_result)) bool store_kit_sound(const knowhow_store_state *state);
__attribute__((warn_unused_result)) bool store_kit_holds(const knowhow_store_state *state, uint32_t article, uint32_t version, const char *text);

#endif
