#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/fmt/hooksig/hooksig.h"

enum { CUT_BYTES = 3, OUT_BYTES = 600, MARK_BYTE = 0xAB, CHALLENGE_BYTES = 256 };

static uint8_t hooksig_challenge_fuzz_out[OUT_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static bool hooksig_challenge_fuzz_known(hooksig_rc_t result) {
    return result >= HOOKSIG_OK && result <= HOOKSIG_BAD_BYTES;
}

static void hooksig_challenge_fuzz_valid(void) {
    static const uint8_t query[] =
        "hub.mode=subscribe&hub.verify_token=verify-token&hub.challenge=hello";
    static const uint8_t token[] = "verify-token";
    hooksig_out_t out = {hooksig_challenge_fuzz_out, OUT_BYTES, 0};
    hooksig_bytes_t query_value = {query, sizeof query - 1};
    hooksig_bytes_t token_value = {token, sizeof token - 1};
    if (hooksig_challenge(query_value, token_value, &out) != HOOKSIG_ANSWER) abort();
    if (out.length != 5) abort();
}

static void hooksig_challenge_fuzz_split(const uint8_t *data, size_t size) {
    if (size < CUT_BYTES) return;
    size_t capacity = data[0];
    hooksig_out_t out = {hooksig_challenge_fuzz_out, capacity, MARK_BYTE};
    size_t available = size - CUT_BYTES;
    size_t query_length = data[1] % (available + 1);
    size_t rest = available - query_length;
    size_t token_length = data[2] % (rest + 1);
    hooksig_bytes_t query = {data + CUT_BYTES, query_length};
    hooksig_bytes_t token = {data + CUT_BYTES + query_length, token_length};
    hooksig_rc_t result = hooksig_challenge(query, token, &out);
    if (!hooksig_challenge_fuzz_known(result)) abort();
    if (result == HOOKSIG_ANSWER) {
        if (out.length > CHALLENGE_BYTES || out.length > capacity) abort();
    } else if (out.length != MARK_BYTE) {
        abort();
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    hooksig_challenge_fuzz_valid();
    hooksig_challenge_fuzz_split(data, size);
    return 0;
}
