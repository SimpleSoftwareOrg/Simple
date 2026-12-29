#ifndef LIB_FMT_PERSONSEAL_TESTS_PERSONSEAL_KIT_H
#define LIB_FMT_PERSONSEAL_TESTS_PERSONSEAL_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/personseal/personseal.h"

enum { PERSONSEAL_KIT_SEALED_MOST = PERSONSEAL_TEXT_MOST + PERSONSEAL_ADDED_BYTES };

extern const uint8_t personseal_kit_key[PERSONSEAL_KEY_BYTES];
extern const uint8_t personseal_kit_other_key[PERSONSEAL_KEY_BYTES];
extern const uint8_t personseal_kit_nonce[PERSONSEAL_NONCE_BYTES];

__attribute__((warn_unused_result)) personseal_label personseal_kit_label(uint8_t text_sort);
__attribute__((warn_unused_result)) core_str_t personseal_kit_view(const uint8_t *bytes, size_t length);
__attribute__((warn_unused_result)) core_str_t personseal_kit_seal(const personseal_label *label, core_str_t text);
__attribute__((warn_unused_result)) personseal_rc personseal_kit_open(const personseal_label *label, core_str_t sealed);
__attribute__((warn_unused_result)) core_str_t personseal_kit_opened(void);
__attribute__((warn_unused_result)) bool personseal_kit_opened_zero(void);

#endif
