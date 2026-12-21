#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/pct/pct.h"

enum {
    PCT_ROUNDTRIP_FUZZ_INPUT_MAX = 4096,
    PCT_ROUNDTRIP_FUZZ_ENCODED_MAX = PCT_ROUNDTRIP_FUZZ_INPUT_MAX * 3,
    PCT_ROUNDTRIP_FUZZ_CANARY_BYTES = 32
};

static char pct_roundtrip_fuzz_input[PCT_ROUNDTRIP_FUZZ_INPUT_MAX];
static char pct_roundtrip_fuzz_encoded[PCT_ROUNDTRIP_FUZZ_ENCODED_MAX + 1];
static char pct_roundtrip_fuzz_decoded[PCT_ROUNDTRIP_FUZZ_INPUT_MAX + 1];
static char pct_roundtrip_fuzz_overflow[PCT_ROUNDTRIP_FUZZ_ENCODED_MAX + PCT_ROUNDTRIP_FUZZ_CANARY_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void pct_roundtrip_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool pct_roundtrip_fuzz_unreserved(unsigned char symbol) {
    bool upper = symbol >= 'A' && symbol <= 'Z';
    bool lower = symbol >= 'a' && symbol <= 'z';
    bool digit = symbol >= '0' && symbol <= '9';
    bool mark = symbol == '-' || symbol == '.' || symbol == '_' || symbol == '~';
    return upper || lower || digit || mark;
}

static bool pct_roundtrip_fuzz_upper_hex(unsigned char symbol) {
    bool digit = symbol >= '0' && symbol <= '9';
    bool letter = symbol >= 'A' && symbol <= 'F';
    return digit || letter;
}

static bool pct_roundtrip_fuzz_canary_intact(const char *buffer, size_t offset, size_t length) {
    for (size_t index = offset; index < length; index++) {
        if (buffer[index] != 'Z') {
            return false;
        }
    }
    return true;
}

static void pct_roundtrip_fuzz_check_shape(core_str_t encoded) {
    size_t index = 0;
    while (index < encoded.len) {
        unsigned char symbol = (unsigned char)encoded.ptr[index];
        if (symbol == '%') {
            pct_roundtrip_fuzz_require(index + 2 < encoded.len);
            unsigned char high = (unsigned char)encoded.ptr[index + 1];
            unsigned char low = (unsigned char)encoded.ptr[index + 2];
            pct_roundtrip_fuzz_require(pct_roundtrip_fuzz_upper_hex(high));
            pct_roundtrip_fuzz_require(pct_roundtrip_fuzz_upper_hex(low));
            index += 3;
        } else {
            pct_roundtrip_fuzz_require(pct_roundtrip_fuzz_unreserved(symbol));
            index += 1;
        }
    }
}

static core_str_t pct_roundtrip_fuzz_check_encode_decode(core_str_t input) {
    core_buf_t encoded_buffer;
    pct_roundtrip_fuzz_require(core_buf_init(&encoded_buffer, pct_roundtrip_fuzz_encoded,
                                             sizeof pct_roundtrip_fuzz_encoded));
    url_status_t encode_status = url_pct_encode(&encoded_buffer, input);
    pct_roundtrip_fuzz_require(encode_status == URL_OK);
    pct_roundtrip_fuzz_require(!core_buf_overflow(&encoded_buffer));
    core_str_t encoded = core_buf_str(&encoded_buffer);
    pct_roundtrip_fuzz_check_shape(encoded);
    pct_roundtrip_fuzz_require(encoded.len <= input.len * 3);
    core_buf_t decoded_buffer;
    pct_roundtrip_fuzz_require(core_buf_init(&decoded_buffer, pct_roundtrip_fuzz_decoded,
                                             sizeof pct_roundtrip_fuzz_decoded));
    url_status_t decode_status = url_pct_decode(&decoded_buffer, encoded);
    pct_roundtrip_fuzz_require(decode_status == URL_OK);
    pct_roundtrip_fuzz_require(!core_buf_overflow(&decoded_buffer));
    pct_roundtrip_fuzz_require(core_buf_len(&decoded_buffer) == input.len);
    pct_roundtrip_fuzz_require(memcmp(pct_roundtrip_fuzz_decoded, input.ptr, input.len) == 0);
    return encoded;
}

static void pct_roundtrip_fuzz_check_exact(core_str_t input, core_str_t encoded) {
    memset(pct_roundtrip_fuzz_overflow, 'Z', sizeof pct_roundtrip_fuzz_overflow);
    core_buf_t exact_buffer;
    size_t capacity = encoded.len + 1;
    pct_roundtrip_fuzz_require(core_buf_init(&exact_buffer, pct_roundtrip_fuzz_overflow, capacity));
    url_status_t status = url_pct_encode(&exact_buffer, input);
    pct_roundtrip_fuzz_require(status == URL_OK);
    pct_roundtrip_fuzz_require(!core_buf_overflow(&exact_buffer));
    pct_roundtrip_fuzz_require(core_buf_len(&exact_buffer) == encoded.len);
    pct_roundtrip_fuzz_require(memcmp(pct_roundtrip_fuzz_overflow, encoded.ptr, encoded.len) == 0);
    pct_roundtrip_fuzz_require(pct_roundtrip_fuzz_canary_intact(pct_roundtrip_fuzz_overflow, capacity,
                                                                sizeof pct_roundtrip_fuzz_overflow));
}

static void pct_roundtrip_fuzz_check_refusal(core_str_t input, core_str_t encoded) {
    memset(pct_roundtrip_fuzz_overflow, 'Z', sizeof pct_roundtrip_fuzz_overflow);
    core_buf_t short_buffer;
    size_t capacity = encoded.len;
    pct_roundtrip_fuzz_require(core_buf_init(&short_buffer, pct_roundtrip_fuzz_overflow, capacity));
    url_status_t status = url_pct_encode(&short_buffer, input);
    pct_roundtrip_fuzz_require(status == URL_E_OVERFLOW);
    pct_roundtrip_fuzz_require(core_buf_overflow(&short_buffer));
    core_str_t partial = core_buf_str(&short_buffer);
    pct_roundtrip_fuzz_require(partial.len < encoded.len);
    pct_roundtrip_fuzz_require(memcmp(partial.ptr, encoded.ptr, partial.len) == 0);
    pct_roundtrip_fuzz_check_shape(partial);
    pct_roundtrip_fuzz_require(pct_roundtrip_fuzz_canary_intact(pct_roundtrip_fuzz_overflow, capacity,
                                                                sizeof pct_roundtrip_fuzz_overflow));
}

static void pct_roundtrip_fuzz_check_zero_refusal(core_str_t input) {
    core_buf_t zero_buffer;
    pct_roundtrip_fuzz_require(core_buf_init(&zero_buffer, NULL, 0));
    url_status_t status = url_pct_encode(&zero_buffer, input);
    pct_roundtrip_fuzz_require(status == URL_E_OVERFLOW);
    pct_roundtrip_fuzz_require(core_buf_overflow(&zero_buffer));
    pct_roundtrip_fuzz_require(core_buf_len(&zero_buffer) == 0);
}

static void pct_roundtrip_fuzz_check_overflow(core_str_t input, core_str_t encoded) {
    if (encoded.len == 0) {
        core_buf_t empty_buffer;
        pct_roundtrip_fuzz_require(core_buf_init(&empty_buffer, NULL, 0));
        url_status_t status = url_pct_encode(&empty_buffer, input);
        pct_roundtrip_fuzz_require(status == URL_OK);
        pct_roundtrip_fuzz_require(!core_buf_overflow(&empty_buffer));
        return;
    }
    pct_roundtrip_fuzz_check_exact(input, encoded);
    pct_roundtrip_fuzz_check_refusal(input, encoded);
    pct_roundtrip_fuzz_check_zero_refusal(input);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t length = size;
    if (length > PCT_ROUNDTRIP_FUZZ_INPUT_MAX) {
        length = PCT_ROUNDTRIP_FUZZ_INPUT_MAX;
    }
    if (length > 0) {
        memcpy(pct_roundtrip_fuzz_input, data, length);
    }
    core_str_t input = {pct_roundtrip_fuzz_input, length};
    core_str_t encoded = pct_roundtrip_fuzz_check_encode_decode(input);
    pct_roundtrip_fuzz_check_overflow(input, encoded);
    return 0;
}
