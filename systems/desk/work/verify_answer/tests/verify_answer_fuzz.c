#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/desk/work/verify_answer/verify_answer.h"

static const uint8_t verify_answer_fuzz_ids[65] = {
    1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u,
    17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u,
    33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u,
    49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u, 62u, 63u, 64u,
    1u
};

static const uint8_t verify_answer_fuzz_short_ids[4] = {1u, 3u, 7u, 64u};

static const verify_answer_steps *verify_answer_fuzz_steps_for(uint8_t mode,
                                                               verify_answer_steps *storage) {
    *storage = (verify_answer_steps){.ids = verify_answer_fuzz_ids, .count = 64u};
    if (mode == 1u) {
        storage->ids = verify_answer_fuzz_short_ids;
        storage->count = 4u;
    } else if (mode == 2u) {
        return NULL;
    } else if (mode == 3u) {
        storage->ids = NULL;
    } else if (mode == 4u) {
        storage->count = 0u;
    } else if (mode == 5u) {
        storage->count = 65u;
    }
    return storage;
}

static void verify_answer_fuzz_check_point(const verify_answer_result *result) {
    if (result->answer_code != 3u || result->point_x >= 1280u || result->point_y >= 800u) abort();
    if (result->step_id != 0u) abort();
}

static void verify_answer_fuzz_check_readback(const verify_answer_result *result) {
    if (result->answer_code < 4u || result->answer_code > 6u) abort();
    if (result->point_x != 0u || result->point_y != 0u || result->step_id != 0u) abort();
}

static void verify_answer_fuzz_check_step(const verify_answer_result *result) {
    if (result->answer_code != 1u || result->step_id < 1u || result->step_id > 64u) abort();
    if (result->point_x != 0u || result->point_y != 0u) abort();
}

static void verify_answer_fuzz_check_yes_no(const verify_answer_result *result) {
    if (result->answer_code < 1u || result->answer_code > 2u) abort();
    if (result->point_x != 0u || result->point_y != 0u || result->step_id != 0u) abort();
}

static void verify_answer_fuzz_check_refusal(const verify_answer_result *result) {
    if (result->answer_code != 8u) abort();
    if (result->point_x != 0u) abort();
    if (result->point_y != 0u) abort();
    if (result->step_id != 0u) abort();
}

static void verify_answer_fuzz_check(bool parsed, uint8_t question_id, const verify_answer_result *result) {
    if (!parsed) {
        verify_answer_fuzz_check_refusal(result);
        return;
    }
    if (question_id < 1u || question_id > 8u) abort();
    if (question_id == 4u) verify_answer_fuzz_check_point(result);
    else if (question_id == 7u) verify_answer_fuzz_check_readback(result);
    else if (question_id == 8u) verify_answer_fuzz_check_step(result);
    else verify_answer_fuzz_check_yes_no(result);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    verify_answer_result result = {0};
    verify_answer_steps steps_storage;
    const verify_answer_steps *steps;
    char reply_buffer[258];
    core_str_t reply;
    size_t copy_len;
    bool parsed;
    if (data == NULL || size < 2u) return 0;
    steps = verify_answer_fuzz_steps_for(data[1], &steps_storage);
    reply.ptr = reply_buffer;
    reply.len = size - 2u;
    copy_len = reply.len > sizeof reply_buffer ? sizeof reply_buffer : reply.len;
    if (copy_len > 0u) memcpy(reply_buffer, data + 2u, copy_len);
    parsed = verify_answer_parse(data[0], steps, reply, &result);
    verify_answer_fuzz_check(parsed, data[0], &result);
    parsed = verify_answer_parse(data[0], steps, (core_str_t){NULL, (size_t)(data[1] & 1u)}, &result);
    verify_answer_fuzz_check(parsed, data[0], &result);
    parsed = verify_answer_parse(data[0], steps, reply, NULL);
    if (parsed) abort();
    return 0;
}
