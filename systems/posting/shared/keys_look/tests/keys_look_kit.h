#ifndef SYSTEMS_POSTING_SHARED_KEYS_LOOK_TESTS_KEYS_LOOK_KIT_H
#define SYSTEMS_POSTING_SHARED_KEYS_LOOK_TESTS_KEYS_LOOK_KIT_H

#include "systems/posting/shared/keys_look/keys_look.h"

enum { KEYS_LOOK_KIT_NOW = 1766480400, KEYS_LOOK_KIT_OWNER = 6, KEYS_LOOK_KIT_HEX = 65 };

__attribute__((warn_unused_result)) keys_look_key keys_look_kit_key(uint32_t number, uint32_t account);
__attribute__((warn_unused_result)) keys_look_ask keys_look_kit_ask(const keys_look_key *keys, size_t count);
__attribute__((warn_unused_result)) const char *keys_look_kit_screen(const keys_look_ask *ask);
__attribute__((warn_unused_result)) size_t keys_look_kit_length(void);
__attribute__((warn_unused_result)) const char *keys_look_kit_line(uint32_t number);
__attribute__((warn_unused_result)) const char *keys_look_kit_digest(const char *bytes);
__attribute__((warn_unused_result)) keys_look_room *keys_look_kit_room(void);

#endif
