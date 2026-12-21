#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/desk/work/verify_answer/verify_answer.h"

static const uint8_t verify_answer_fuzz_ids[64] = {
    1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u,
    17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u,
    33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u,
    49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u, 62u, 63u, 64u
};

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

static void verify_answer_fuzz_check(bool parsed, uint8_t question_id, const verify_answer_result *result) {
    if (!parsed) {
        if (result->answer_code != 8u) abort();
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
    verify_answer_steps steps = {.ids = verify_answer_fuzz_ids, .count = 64u};
    char reply_buffer[258];
    size_t reply_length;
    core_str_t reply;
    bool parsed;
    if (size == 0u) return 0;
    reply_length = size - 1u;
    if (reply_length > sizeof reply_buffer) reply_length = sizeof reply_buffer;
    if (reply_length > 0u) memcpy(reply_buffer, data + 1u, reply_length);
    reply.ptr = reply_buffer;
    reply.len = size - 1u;
    parsed = verify_answer_parse(data[0], &steps, reply, &result);
    verify_answer_fuzz_check(parsed, data[0], &result);
    return 0;
}
