#ifndef SYSTEMS_OUTSIDE_D1_D1_TEXT_D1_TEXT_H
#define SYSTEMS_OUTSIDE_D1_D1_TEXT_D1_TEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { D1_TEXT_ID_BYTES = 16, D1_TEXT_NAME_MAX = 56, D1_TEXT_SLUG_SUFFIX = 6, D1_TEXT_SLUG_BODY = D1_TEXT_NAME_MAX - D1_TEXT_SLUG_SUFFIX };

__attribute__((warn_unused_result)) bool d1_text_time_ms(core_str_t text, int64_t *millis);
__attribute__((warn_unused_result)) bool d1_text_key_ms(core_str_t text, int64_t *millis);
__attribute__((warn_unused_result)) bool d1_text_arrival(core_str_t text, uint16_t *minutes);
__attribute__((warn_unused_result)) bool d1_text_uuid(core_str_t text, uint8_t ident[D1_TEXT_ID_BYTES]);
__attribute__((warn_unused_result)) bool d1_text_all_zero(const uint8_t *bytes, size_t count);
__attribute__((warn_unused_result)) uint64_t d1_text_notes_hash(core_str_t notes);
__attribute__((warn_unused_result)) core_str_t d1_text_cut(core_str_t text, size_t most);
__attribute__((warn_unused_result)) size_t d1_text_slug_body(core_str_t name, char body[D1_TEXT_SLUG_BODY], bool *fits);
__attribute__((warn_unused_result)) size_t d1_text_slug_join(core_str_t body, bool fits, int32_t local_day, char out[D1_TEXT_NAME_MAX]);

#endif
