#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/desk/work/verify_question/verify_question.h"

static char verify_question_fuzz_label[64];
static uint8_t verify_question_fuzz_ids[64];
static char verify_question_fuzz_buffer[1024];

static void verify_question_fuzz_label_target(const uint8_t *data, size_t target_len,
                                              verify_question_target *target) {
    if (target_len > 0u && target_len <= 64u) memcpy(verify_question_fuzz_label, data + 1u, target_len);
    target->label = (core_str_t){target_len > 0u ? verify_question_fuzz_label : NULL, target_len};
}

static void verify_question_fuzz_steps_target(const uint8_t *data, size_t target_len,
                                              verify_question_target *target) {
    for (size_t index = 0u; index < 64u; index++) {
        verify_question_fuzz_ids[index] =
            target_len > 0u ? (uint8_t)(1u + data[1u + index % target_len] % 64u) : 0u;
    }
    target->step_ids = verify_question_fuzz_ids;
    target->step_count = target_len > 0u ? (uint16_t)(data[1] % 66u) : 0u;
}

static const verify_question_target *verify_question_fuzz_make_target(uint8_t question_id, const uint8_t *data,
                                                                      size_t size, verify_question_target *target) {
    size_t target_len = size > 1u ? size - 1u : 0u;
    if (question_id == 4u) {
        verify_question_fuzz_label_target(data, target_len, target);
        return target;
    }
    if (question_id == 5u) {
        target->field_code = target_len > 0u ? data[1] : 0u;
        return target;
    }
    if (question_id == 8u) {
        verify_question_fuzz_steps_target(data, target_len, target);
        return target;
    }
    return NULL;
}

static void verify_question_fuzz_check(verify_question_rc status, uint8_t question_id,
                                       const verify_question_output *out) {
    if (status != 0) {
        if (out->prefix_bytes != 0u || out->suffix_bytes != 0u) abort();
        return;
    }
    if (question_id < 1u || question_id > 8u) abort();
    if (out->prefix_bytes == 0u) abort();
    if (out->prefix_bytes > out->capacity) abort();
    if (out->suffix_bytes > out->capacity - out->prefix_bytes) abort();
    if ((question_id == 5u) != (out->suffix_bytes > 0u)) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    playbook_rect_t region = {0u, 0u, 1280u, 800u};
    verify_question_target target = {0};
    verify_question_output out = {0};
    const verify_question_target *target_ptr;
    verify_question_rc status;
    if (size == 0u) return 0;
    out.buffer = verify_question_fuzz_buffer;
    out.capacity = (size_t)data[size - 1u] * 4u;
    if (out.capacity > sizeof verify_question_fuzz_buffer) out.capacity = sizeof verify_question_fuzz_buffer;
    target_ptr = verify_question_fuzz_make_target(data[0], data, size, &target);
    status = verify_question_build(data[0], &region, target_ptr, &out);
    verify_question_fuzz_check(status, data[0], &out);
    return 0;
}
