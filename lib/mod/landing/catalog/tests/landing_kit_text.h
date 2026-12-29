#ifndef LIB_MOD_LANDING_CATALOG_TESTS_LANDING_KIT_TEXT_H
#define LIB_MOD_LANDING_CATALOG_TESTS_LANDING_KIT_TEXT_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/mod/landing/catalog/landing_catalog.h"

enum { LANDING_KIT_QUESTIONS = 128 };

__attribute__((warn_unused_result)) bool landing_kit_digest(core_str_t word, uint8_t digest[LANDING_DIGEST_BYTES]);
__attribute__((warn_unused_result)) bool landing_kit_id(core_str_t word, uint8_t digest[LANDING_DIGEST_BYTES]);
__attribute__((warn_unused_result)) bool landing_kit_question(core_str_t line, core_buf_t *text);
void landing_kit_hex(core_buf_t *into, const uint8_t *bytes, uint32_t count);

#endif
