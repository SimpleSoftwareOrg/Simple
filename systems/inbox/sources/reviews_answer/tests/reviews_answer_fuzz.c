#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/inbox/sources/reviews_answer/reviews_answer.h"

static reviews_answer_work reviews_answer_fuzz_work;
static uint16_t reviews_answer_fuzz_accepted;

static void reviews_answer_fuzz_sink(void *context, const reviews_answer_item *item) {
    (void)context;
    (void)item;
    reviews_answer_fuzz_accepted += 1U;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t body = {NULL, 0};
    memset(&reviews_answer_fuzz_work, 0, sizeof reviews_answer_fuzz_work);
    reviews_answer_fuzz_accepted = 0;
    if (size > 0U) memcpy(&body.ptr, &data, sizeof body.ptr);
    body.len = size;
    if (size >= 1U && (data[0] & 1U) != 0U) {
        memcpy(reviews_answer_fuzz_work.target_account, "100001", 6);
        memcpy(reviews_answer_fuzz_work.target_location, "200002", 6);
        reviews_answer_fuzz_work.target_account_bytes = 6;
        reviews_answer_fuzz_work.target_location_bytes = 6;
        reviews_answer_fuzz_work.has_target = 1;
    }
    if (size >= 2U && (data[1] & 1U) != 0U) reviews_answer_fuzz_work.cutoff.utc = 1769900000;
    (void)reviews_answer_parse_envelope(&reviews_answer_fuzz_work, body, reviews_answer_fuzz_sink, NULL);
    (void)reviews_answer_fuzz_accepted;
    memset(reviews_answer_fuzz_work.reader.text, 0, sizeof reviews_answer_fuzz_work.reader.text);
    return 0;
}
