#include "tools/nodelab/labdigest.h"

#include <string.h>

#include "lib/fmt/sha256/sha256.h"

enum { LAB_LENGTH_BYTES = 8, LAB_BYTE_BITS = 8, LAB_NIBBLE_BITS = 4 };

bool labdigest_output(uint64_t job, core_str_t key, core_buf_t *output) {
    core_buf_put_str(output, core_str_from_cstr("job "));
    core_buf_put_u64(output, job);
    core_buf_put_str(output, core_str_from_cstr(" try "));
    core_buf_put_str(output, key);
    core_buf_put_char(output, '\n');
    return !core_buf_overflow(output);
}

static bool step(uint8_t state[SHA256_BYTES], const void *piece, size_t len) {
    uint8_t joined[SHA256_BYTES + LAB_OUTPUT_BYTES];
    if (len > LAB_OUTPUT_BYTES) return false;
    memcpy(joined, state, SHA256_BYTES);
    memcpy(joined + SHA256_BYTES, piece, len);
    return sha256_of(joined, SHA256_BYTES + len, state);
}

bool labdigest_of(core_str_t output, core_buf_t *digest) {
    static const char hex[] = "0123456789abcdef";
    uint8_t state[SHA256_BYTES] = {0};
    uint8_t length[LAB_LENGTH_BYTES] = {0};
    const uint8_t nothing[LAB_LENGTH_BYTES] = {0};
    for (uint32_t index = 0; index < LAB_LENGTH_BYTES; index++) length[index] = (uint8_t)(output.len >> (index * LAB_BYTE_BITS));
    if (!step(state, length, sizeof length) || !step(state, output.ptr, output.len) || !step(state, nothing, sizeof nothing)) return false;
    for (uint32_t index = 0; index < SHA256_BYTES; index++) {
        core_buf_put_char(digest, hex[state[index] >> LAB_NIBBLE_BITS]);
        core_buf_put_char(digest, hex[state[index] & 0xfu]);
    }
    return !core_buf_overflow(digest);
}
