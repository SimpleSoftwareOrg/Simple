#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/desk/work/verify_rules/verify_rules.h"

static work_preview_fields verify_rules_fuzz_preview_header;
static work_field_ref verify_rules_fuzz_refs[WORK_PREVIEW_FIELDS_MAX];
static work_typed_fields verify_rules_fuzz_typed_header;
static work_typed_field verify_rules_fuzz_typed_records[WORK_TYPED_FIELDS_MAX];
static work_readback_loaded verify_rules_fuzz_readback_header;
static work_step verify_rules_fuzz_steps[WORK_READBACK_STEPS_MAX];
static unsigned char verify_rules_fuzz_preview_buffer[2048];
static unsigned char verify_rules_fuzz_tail[WORK_PREVIEW_FIELDS_MAX * WORK_FIELD_REF_BYTES];

static void verify_rules_fuzz_fill(void *dest, size_t bytes, const uint8_t *data, size_t size) {
    unsigned char *out = dest;
    for (size_t index = 0; index < bytes; index++) {
        out[index] = size == 0u ? 0u : data[index % size];
    }
}

static void verify_rules_fuzz_preview(const uint8_t *data, size_t size) {
    memset(&verify_rules_fuzz_preview_header, 0, sizeof verify_rules_fuzz_preview_header);
    uint16_t count = size > 1u ? (uint16_t)(data[1] % 16u) : 0u;
    verify_rules_fuzz_preview_header.field_count = count;
    verify_rules_fuzz_preview_header.step_index = size > 2u ? data[2] : 0u;
    verify_rules_fuzz_fill(verify_rules_fuzz_refs, sizeof verify_rules_fuzz_refs, data, size);
    uint32_t packed = verify_rules_pack_preview(&verify_rules_fuzz_preview_header, verify_rules_fuzz_refs,
                                                verify_rules_fuzz_preview_buffer,
                                                sizeof verify_rules_fuzz_preview_buffer);
    if (packed != 0u) {
        if (packed != WORK_PREVIEW_FIELDS_BYTES + (uint32_t)count * WORK_FIELD_REF_BYTES) abort();
        if (!verify_rules_preview_header_ok(&verify_rules_fuzz_preview_header,
                                            packed - WORK_PREVIEW_FIELDS_BYTES)) abort();
        if (!verify_rules_preview_tail_ok(verify_rules_fuzz_preview_buffer + WORK_PREVIEW_FIELDS_BYTES,
                                          packed - WORK_PREVIEW_FIELDS_BYTES, count)) abort();
    }
    (void)verify_rules_preview_tail_ok(data, (uint32_t)size, count);
}

static void verify_rules_fuzz_typed(const uint8_t *data, size_t size) {
    verify_rules_typed_fields typed_info;
    uint16_t pair[2] = {0, 0};
    memset(&verify_rules_fuzz_preview_header, 0, sizeof verify_rules_fuzz_preview_header);
    verify_rules_fuzz_preview_header.field_count = size > 0u ? (uint16_t)(data[0] % 16u) : 0u;
    verify_rules_fuzz_fill(&verify_rules_fuzz_typed_header, sizeof verify_rules_fuzz_typed_header, data, size);
    verify_rules_fuzz_fill(verify_rules_fuzz_typed_records, sizeof verify_rules_fuzz_typed_records, data, size);
    verify_rules_fuzz_fill(verify_rules_fuzz_tail, sizeof verify_rules_fuzz_tail, data, size);
    typed_info.fields = verify_rules_fuzz_typed_records;
    typed_info.count = size > 1u ? (uint16_t)(data[1] % 16u) : 0u;
    (void)verify_rules_typed_fields_ok(&verify_rules_fuzz_typed_header, verify_rules_fuzz_tail, (uint32_t)size);
    (void)verify_rules_find_typed_diff(&verify_rules_fuzz_preview_header, verify_rules_fuzz_tail, &typed_info, pair);
}

static uint8_t verify_rules_fuzz_byte(const uint8_t *data, size_t size, size_t index) {
    return index < size ? data[index] : 0u;
}

static void verify_rules_fuzz_readback_pack(const uint8_t *data, size_t size) {
    memset(&verify_rules_fuzz_readback_header, 0, sizeof verify_rules_fuzz_readback_header);
    uint16_t count = (uint16_t)(verify_rules_fuzz_byte(data, size, 1) % 20u);
    verify_rules_fuzz_readback_header.step_count = count;
    verify_rules_fuzz_readback_header.address_step = verify_rules_fuzz_byte(data, size, 2);
    verify_rules_fuzz_readback_header.max_tries = verify_rules_fuzz_byte(data, size, 3);
    verify_rules_fuzz_readback_header.spacing_ticks = verify_rules_fuzz_byte(data, size, 4);
    verify_rules_fuzz_fill(verify_rules_fuzz_steps, sizeof verify_rules_fuzz_steps, data, size);
    uint32_t packed = verify_rules_pack_readback(&verify_rules_fuzz_readback_header, verify_rules_fuzz_steps,
                                                 verify_rules_fuzz_preview_buffer,
                                                 sizeof verify_rules_fuzz_preview_buffer);
    if (packed == 0u) return;
    if (packed != WORK_READBACK_LOADED_BYTES + (uint32_t)count * WORK_STEP_BYTES) abort();
    if (!verify_rules_readback_header_ok(&verify_rules_fuzz_readback_header,
                                         packed - WORK_READBACK_LOADED_BYTES)) abort();
    if (!verify_rules_readback_tail_ok(verify_rules_fuzz_preview_buffer + WORK_READBACK_LOADED_BYTES,
                                       packed - WORK_READBACK_LOADED_BYTES, count)) abort();
}

static void verify_rules_fuzz_readback_text(const uint8_t *data, size_t size) {
    uint16_t count = (uint16_t)(verify_rules_fuzz_byte(data, size, 1) % 20u);
    char text[WORK_NAME_BYTES];
    (void)verify_rules_readback_tail_ok(data, (uint32_t)size, count);
    verify_rules_fuzz_fill(text, sizeof text, data, size);
    uint16_t limit = (uint16_t)(verify_rules_fuzz_byte(data, size, 5) % (WORK_NAME_BYTES + 1u));
    uint16_t length = verify_rules_cstr_len(text, limit);
    (void)verify_rules_ref_allowed(verify_rules_fuzz_byte(data, size, 6), text, length);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size == 0u) return 0;
    (void)verify_rules_step_in_mask(((uint64_t)data[0] << 8) | data[size - 1u], size > 1u ? data[1] : 0u);
    uint8_t first[WORK_HASH_BYTES];
    uint8_t second[WORK_HASH_BYTES];
    verify_rules_fuzz_fill(first, sizeof first, data, size);
    verify_rules_fuzz_fill(second, sizeof second, data, size);
    (void)verify_rules_hash_equal(first, second);
    (void)verify_rules_add_ticks_sat((uint32_t)size, data[0]);
    (void)verify_rules_clock_delta(data[0], (uint32_t)size);
    (void)verify_rules_question_ignored(data[0]);
    (void)verify_rules_effective_max_tries(data[0]);
    (void)verify_rules_effective_spacing(data[0]);
    verify_rules_fuzz_preview(data, size);
    verify_rules_fuzz_typed(data, size);
    verify_rules_fuzz_readback_pack(data, size);
    verify_rules_fuzz_readback_text(data, size);
    return 0;
}
