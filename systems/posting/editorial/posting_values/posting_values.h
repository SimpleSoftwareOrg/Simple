#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_VALUES_POSTING_VALUES_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_VALUES_POSTING_VALUES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"

enum {
    POSTING_VALUES_EMAIL_MIN = 3,
    POSTING_VALUES_EMAIL_MAX = 64
};

__attribute__((warn_unused_result)) bool posting_values_all_zero(const uint8_t *bytes, size_t count);
__attribute__((warn_unused_result)) bool posting_values_narrow_u8(uint64_t value, uint8_t *out);
__attribute__((warn_unused_result)) bool posting_values_narrow_u16(uint64_t value, uint16_t *out);
__attribute__((warn_unused_result)) bool posting_values_narrow_u32(uint64_t value, uint32_t *out);
__attribute__((warn_unused_result)) bool posting_values_narrow_i32(int64_t value, int32_t *out);
__attribute__((warn_unused_result)) bool posting_values_valid_name(core_str_t text);
__attribute__((warn_unused_result)) bool posting_values_valid_lang(core_str_t text);
__attribute__((warn_unused_result)) bool posting_values_valid_https_url(core_str_t text);
__attribute__((warn_unused_result)) bool posting_values_valid_route_val(core_str_t text);
__attribute__((warn_unused_result)) bool posting_values_valid_term_text(core_str_t text);
__attribute__((warn_unused_result)) bool posting_values_parse_hex_id(core_str_t text, uint8_t out[EDITORIAL_ID_BYTES]);
void posting_values_hash_bytes(const void *bytes, size_t len, uint8_t out[EDITORIAL_HASH_BYTES]);
__attribute__((warn_unused_result)) bool posting_values_zone_valid(const editorial_rule_zone_set *zone);
__attribute__((warn_unused_result)) bool posting_values_same_email(const char *left, uint32_t left_len, const char *right, uint32_t right_len);
__attribute__((warn_unused_result)) bool posting_values_ticket_valid(const call_request *event);
__attribute__((warn_unused_result)) bool posting_values_want_section(uint8_t section, uint8_t target);
__attribute__((warn_unused_result)) bool posting_values_owner_len_ok(uint8_t count, const uint8_t *lens, uint32_t idx);

#endif
