#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/pct/pct.h"

enum {
    PCT_DECODE_FUZZ_INPUT_MAX = 4096,
    PCT_DECODE_FUZZ_ENCODED_MAX = PCT_DECODE_FUZZ_INPUT_MAX * 3
};

static char pct_decode_fuzz_input[PCT_DECODE_FUZZ_INPUT_MAX];
static char pct_decode_fuzz_decoded[PCT_DECODE_FUZZ_INPUT_MAX + 1];
static char pct_decode_fuzz_encoded[PCT_DECODE_FUZZ_ENCODED_MAX + 1];
static char pct_decode_fuzz_second[PCT_DECODE_FUZZ_INPUT_MAX + 1];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void pct_decode_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool pct_decode_fuzz_hex_digit(unsigned char symbol) {
    bool digit = symbol >= '0' && symbol <= '9';
    bool lower = symbol >= 'a' && symbol <= 'f';
    bool upper = symbol >= 'A' && symbol <= 'F';
    return digit || lower || upper;
}

static bool pct_decode_fuzz_well_formed(core_str_t input) {
    size_t index = 0;
    while (index < input.len) {
        unsigned char symbol = (unsigned char)input.ptr[index];
        if (symbol == '%') {
            if (input.len - index < 3) {
                return false;
            }
            unsigned char high = (unsigned char)input.ptr[index + 1];
            unsigned char low = (unsigned char)input.ptr[index + 2];
            bool high_ok = pct_decode_fuzz_hex_digit(high);
            bool low_ok = pct_decode_fuzz_hex_digit(low);
            if (!high_ok || !low_ok) {
                return false;
            }
            index += 3;
        } else {
            index += 1;
        }
    }
    return true;
}

static void pct_decode_fuzz_check_stability(core_str_t decoded) {
    core_buf_t encoded_buffer;
    pct_decode_fuzz_require(core_buf_init(&encoded_buffer, pct_decode_fuzz_encoded,
                                         sizeof pct_decode_fuzz_encoded));
    url_status_t encode_status = url_pct_encode(&encoded_buffer, decoded);
    pct_decode_fuzz_require(encode_status == URL_OK);
    pct_decode_fuzz_require(!core_buf_overflow(&encoded_buffer));
    core_str_t encoded = core_buf_str(&encoded_buffer);
    core_buf_t second_buffer;
    pct_decode_fuzz_require(core_buf_init(&second_buffer, pct_decode_fuzz_second, decoded.len + 1));
    url_status_t decode_status = url_pct_decode(&second_buffer, encoded);
    pct_decode_fuzz_require(decode_status == URL_OK);
    pct_decode_fuzz_require(!core_buf_overflow(&second_buffer));
    pct_decode_fuzz_require(core_str_eq(core_buf_str(&second_buffer), decoded));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t length = size;
    if (length > PCT_DECODE_FUZZ_INPUT_MAX) {
        length = PCT_DECODE_FUZZ_INPUT_MAX;
    }
    if (length > 0) {
        memcpy(pct_decode_fuzz_input, data, length);
    }
    core_str_t input = {pct_decode_fuzz_input, length};
    bool well_formed = pct_decode_fuzz_well_formed(input);
    core_buf_t decoded_buffer;
    pct_decode_fuzz_require(core_buf_init(&decoded_buffer, pct_decode_fuzz_decoded, length + 1));
    url_status_t status = url_pct_decode(&decoded_buffer, input);
    if (!well_formed) {
        pct_decode_fuzz_require(status == URL_E_INVALID);
        pct_decode_fuzz_require(core_buf_len(&decoded_buffer) == 0);
        pct_decode_fuzz_require(!core_buf_overflow(&decoded_buffer));
        return 0;
    }
    pct_decode_fuzz_require(status == URL_OK);
    pct_decode_fuzz_require(!core_buf_overflow(&decoded_buffer));
    size_t decoded_length = core_buf_len(&decoded_buffer);
    pct_decode_fuzz_require(decoded_length <= length);
    pct_decode_fuzz_check_stability(core_buf_str(&decoded_buffer));
    return 0;
}
