#include <string.h>

#include "systems/desk/work/verify_rules/verify_rules.h"

bool verify_rules_step_in_mask(uint64_t mask, uint16_t step_index) {
    if (step_index > WORK_STEP_INDEX_MAX) return false;
    return (mask & (UINT64_C(1) << step_index)) != 0u;
}

bool verify_rules_hash_equal(const uint8_t first[WORK_HASH_BYTES], const uint8_t second[WORK_HASH_BYTES]) {
    return memcmp(first, second, WORK_HASH_BYTES) == 0;
}

uint32_t verify_rules_add_ticks_sat(uint32_t base, uint32_t delta) {
    if (UINT32_MAX - base < delta) return UINT32_MAX;
    return base + delta;
}

uint32_t verify_rules_clock_delta(uint8_t fresh, uint32_t missed) {
    if (fresh != 0u) return 1u;
    return missed == UINT32_MAX ? UINT32_MAX : missed + 1u;
}

bool verify_rules_question_ignored(uint8_t question_kind) {
    return question_kind == WORK_QKIND_STEP || question_kind == WORK_QKIND_LANDMARK;
}

static bool verify_rules_field_ref_valid(const work_field_ref *ref) {
    uint32_t index;
    if (ref->field_code < WORK_FIELD_TITLE || ref->field_code > WORK_FIELD_MAX) return false;
    for (index = 0; index < sizeof ref->reserved; index++) {
        if (ref->reserved[index] != 0u) return false;
    }
    return true;
}

bool verify_rules_preview_header_ok(const work_preview_fields *header, uint32_t tail_bytes) {
    uint32_t expected;
    if (header == NULL || header->step_index > WORK_STEP_INDEX_MAX) return false;
    if (header->field_count == 0u || header->field_count > WORK_PREVIEW_FIELDS_MAX) return false;
    expected = (uint32_t)header->field_count * WORK_FIELD_REF_BYTES;
    return tail_bytes == expected;
}

bool verify_rules_preview_refs_ok(const work_field_ref *refs, uint16_t count) {
    uint32_t seen = 0u;
    uint16_t index;
    if (refs == NULL || count == 0u || count > WORK_PREVIEW_FIELDS_MAX) return false;
    for (index = 0; index < count; index++) {
        uint32_t bit;
        if (!verify_rules_field_ref_valid(&refs[index])) return false;
        bit = UINT32_C(1) << refs[index].field_code;
        if ((seen & bit) != 0u) return false;
        seen |= bit;
    }
    return true;
}

bool verify_rules_preview_tail_ok(const unsigned char *tail, uint32_t tail_bytes, uint16_t count) {
    uint32_t seen = 0u;
    uint16_t index;
    work_field_ref ref;
    if (tail == NULL || count == 0u || count > WORK_PREVIEW_FIELDS_MAX) return false;
    if (tail_bytes != (uint32_t)count * WORK_FIELD_REF_BYTES) return false;
    for (index = 0; index < count; index++) {
        uint32_t bit;
        memcpy(&ref, tail + (uint32_t)index * WORK_FIELD_REF_BYTES, sizeof ref);
        if (!verify_rules_field_ref_valid(&ref)) return false;
        bit = UINT32_C(1) << ref.field_code;
        if ((seen & bit) != 0u) return false;
        seen |= bit;
    }
    return true;
}

uint32_t verify_rules_pack_preview(const work_preview_fields *header, const work_field_ref *refs,
                                   unsigned char *buffer, uint32_t buffer_bytes) {
    uint32_t tail_bytes;
    uint32_t total;
    if (header == NULL || buffer == NULL || !verify_rules_preview_refs_ok(refs, header->field_count)) return 0u;
    tail_bytes = (uint32_t)header->field_count * WORK_FIELD_REF_BYTES;
    total = WORK_PREVIEW_FIELDS_BYTES + tail_bytes;
    if (total > buffer_bytes || header->step_index > WORK_STEP_INDEX_MAX) return 0u;
    memcpy(buffer, header, WORK_PREVIEW_FIELDS_BYTES);
    memcpy(buffer + WORK_PREVIEW_FIELDS_BYTES, refs, tail_bytes);
    return total;
}

static bool verify_rules_typed_record_ok(const work_typed_field *rec) {
    if (rec->field_len > WORK_SEAMS_FIELD_LEN_MAX) return false;
    if (rec->field_code < WORK_FIELD_TITLE || rec->field_code > WORK_FIELD_MAX) return false;
    for (uint32_t index = 0; index < sizeof rec->reserved; index++) {
        if (rec->reserved[index] != 0u) return false;
    }
    return true;
}

bool verify_rules_typed_fields_ok(const work_typed_fields *header, const unsigned char *tail, uint32_t tail_bytes) {
    uint16_t index;
    work_typed_field rec;
    if (header == NULL || header->step_index > WORK_STEP_INDEX_MAX) return false;
    if (header->field_count == 0u || header->field_count > WORK_TYPED_FIELDS_MAX) return false;
    if (tail == NULL || tail_bytes != (uint32_t)header->field_count * WORK_TYPED_FIELD_BYTES) return false;
    for (index = 0; index < header->field_count; index++) {
        memcpy(&rec, tail + (uint32_t)index * WORK_TYPED_FIELD_BYTES, sizeof rec);
        if (!verify_rules_typed_record_ok(&rec)) return false;
    }
    return true;
}

static bool verify_rules_typed_equal(const work_field_ref *ref, const work_typed_field *typed) {
    return ref->field_code == typed->field_code &&
           verify_rules_hash_equal(ref->field_hash, typed->field_hash);
}

static uint16_t verify_rules_preview_count(const work_preview_fields *header) {
    return header->field_count <= WORK_PREVIEW_FIELDS_MAX ? header->field_count : WORK_PREVIEW_FIELDS_MAX;
}

static uint16_t verify_rules_typed_count(uint16_t count) {
    return count <= WORK_TYPED_FIELDS_MAX ? count : WORK_TYPED_FIELDS_MAX;
}

static uint16_t verify_rules_extra_code(const work_typed_field *typed_fields, const unsigned char *tail,
                                        uint16_t limit, bool tail_has_extra) {
    if (tail_has_extra) {
        work_field_ref extra;
        memcpy(&extra, tail + (uint32_t)limit * WORK_FIELD_REF_BYTES, sizeof extra);
        return extra.field_code;
    }
    return typed_fields[limit].field_code;
}

static bool verify_rules_prefix_diff(const work_preview_fields *header, const unsigned char *tail,
                                     const verify_rules_typed_fields *typed, uint16_t *out_pair) {
    uint16_t shown_count = verify_rules_preview_count(header);
    uint16_t typed_count = verify_rules_typed_count(typed->count);
    uint16_t limit = shown_count < typed_count ? shown_count : typed_count;
    for (uint16_t index = 0; index < limit; index++) {
        work_field_ref ref;
        memcpy(&ref, tail + (uint32_t)index * WORK_FIELD_REF_BYTES, sizeof ref);
        if (!verify_rules_typed_equal(&ref, &typed->fields[index])) {
            out_pair[0] = index;
            out_pair[1] = ref.field_code;
            return true;
        }
    }
    out_pair[0] = limit;
    return false;
}

bool verify_rules_find_typed_diff(const work_preview_fields *header, const unsigned char *tail,
                                  const verify_rules_typed_fields *typed, uint16_t *out_pair) {
    uint16_t shown_count;
    uint16_t typed_count;
    if (header == NULL || tail == NULL || typed == NULL || typed->fields == NULL || out_pair == NULL) return false;
    if (verify_rules_prefix_diff(header, tail, typed, out_pair)) return true;
    shown_count = verify_rules_preview_count(header);
    typed_count = verify_rules_typed_count(typed->count);
    if (shown_count == typed_count) return false;
    out_pair[1] = verify_rules_extra_code(typed->fields, tail, out_pair[0], shown_count > typed_count);
    return true;
}
