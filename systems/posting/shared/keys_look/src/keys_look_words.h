#ifndef SYSTEMS_POSTING_SHARED_KEYS_LOOK_SRC_KEYS_LOOK_WORDS_H
#define SYSTEMS_POSTING_SHARED_KEYS_LOOK_SRC_KEYS_LOOK_WORDS_H

#include "systems/posting/shared/keys_look/keys_look.h"

__attribute__((warn_unused_result)) core_str_t keys_look_clean(keys_look_words *words, core_str_t text);
__attribute__((warn_unused_result)) core_str_t keys_look_title(keys_look_words *words, const keys_look_key *key);
__attribute__((warn_unused_result)) core_str_t keys_look_when(keys_look_words *words, const keys_look_ask *ask, const keys_look_key *key);
__attribute__((warn_unused_result)) core_str_t keys_look_who(keys_look_words *words, core_str_t email);
__attribute__((warn_unused_result)) core_str_t keys_look_use(keys_look_words *words, core_str_t used_by);

#endif
