#ifndef SYSTEMS_DESK_SHARED_CLUB_CALLS_PARSE_SRC_CLUB_CALLS_PARSE_INTERNAL_H
#define SYSTEMS_DESK_SHARED_CLUB_CALLS_PARSE_SRC_CLUB_CALLS_PARSE_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/desk/shared/club_calls_parse/club_calls_parse.h"

typedef struct club_calls_key_row {
    const char *name;
    uint8_t code;
} club_calls_key_row;

__attribute__((warn_unused_result)) bool club_calls_str_lit(core_str_t text, const char *lit);
__attribute__((warn_unused_result)) uint8_t club_calls_lookup_key(const club_calls_key_row *rows, size_t count, core_str_t key);
__attribute__((warn_unused_result)) bool club_calls_hex_decode(core_str_t text, uint8_t *dst, size_t expected_bytes);
__attribute__((warn_unused_result)) bool club_calls_parse_u64(core_str_t text, uint64_t *value);
__attribute__((warn_unused_result)) bool club_calls_parse_i64(core_str_t text, int64_t *value);

#endif
