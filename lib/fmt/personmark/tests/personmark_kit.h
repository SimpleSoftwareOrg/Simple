#ifndef LIB_FMT_PERSONMARK_TESTS_PERSONMARK_KIT_H
#define LIB_FMT_PERSONMARK_TESTS_PERSONMARK_KIT_H

#include <stdint.h>

#include "lib/fmt/personmark/personmark.h"

extern const uint8_t personmark_kit_old_key[PERSONMARK_KEY_BYTES];
extern const uint8_t personmark_kit_new_key[PERSONMARK_KEY_BYTES];
extern const uint8_t personmark_kit_version[PERSONMARK_VERSION_BYTES];
extern const uint8_t personmark_kit_next_version[PERSONMARK_VERSION_BYTES];

__attribute__((warn_unused_result)) personmark_keys personmark_kit_keys(const uint8_t *current, const uint8_t *other);

#endif
