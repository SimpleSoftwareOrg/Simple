#ifndef SYSTEMS_DESK_WORK_VERIFY_RULES_VERIFY_RULES_H
#define SYSTEMS_DESK_WORK_VERIFY_RULES_VERIFY_RULES_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/desk/work/catalog/work_catalog.h"

typedef struct verify_rules_typed_fields {
    const work_typed_field *fields;
    uint16_t count;
} verify_rules_typed_fields;

__attribute__((warn_unused_result)) bool verify_rules_step_in_mask(uint64_t mask, uint16_t step_index);
__attribute__((warn_unused_result)) bool verify_rules_hash_equal(const uint8_t first[WORK_HASH_BYTES], const uint8_t second[WORK_HASH_BYTES]);
__attribute__((warn_unused_result)) uint32_t verify_rules_add_ticks_sat(uint32_t base, uint32_t delta);
__attribute__((warn_unused_result)) uint32_t verify_rules_clock_delta(uint8_t fresh, uint32_t missed);
__attribute__((warn_unused_result)) bool verify_rules_question_ignored(uint8_t question_kind);

__attribute__((warn_unused_result)) bool verify_rules_preview_header_ok(const work_preview_fields *header, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool verify_rules_preview_refs_ok(const work_field_ref *refs, uint16_t count);
__attribute__((warn_unused_result)) bool verify_rules_preview_tail_ok(const unsigned char *tail, uint32_t tail_bytes, uint16_t count);
__attribute__((warn_unused_result)) uint32_t verify_rules_pack_preview(const work_preview_fields *header, const work_field_ref *refs,
                                                                       unsigned char *buffer, uint32_t buffer_bytes);
__attribute__((warn_unused_result)) bool verify_rules_typed_fields_ok(const work_typed_fields *header, const unsigned char *tail, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool verify_rules_find_typed_diff(const work_preview_fields *header, const unsigned char *tail,
                                                                      const verify_rules_typed_fields *typed, uint16_t *out_pair);

__attribute__((warn_unused_result)) uint16_t verify_rules_effective_max_tries(uint16_t value);
__attribute__((warn_unused_result)) uint16_t verify_rules_effective_spacing(uint16_t value);
__attribute__((warn_unused_result)) bool verify_rules_readback_header_ok(const work_readback_loaded *header, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool verify_rules_readback_steps_ok(const work_step *steps, uint16_t count);
__attribute__((warn_unused_result)) bool verify_rules_readback_tail_ok(const unsigned char *tail, uint32_t tail_bytes, uint16_t count);
__attribute__((warn_unused_result)) uint32_t verify_rules_pack_readback(const work_readback_loaded *header, const work_step *steps,
                                                                        unsigned char *buffer, uint32_t buffer_bytes);
__attribute__((warn_unused_result)) uint16_t verify_rules_cstr_len(const char *text, uint16_t limit);
__attribute__((warn_unused_result)) bool verify_rules_ref_allowed(uint8_t step_kind, const char *text_ref, uint16_t text_len);

#endif
