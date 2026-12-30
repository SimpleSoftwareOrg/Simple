#include "lib/fmt/hooksig/hooksig.h"

#include <stdbool.h>
#include <string.h>

enum {
    ESCAPE_BYTES = 3,
    PRINTABLE_LOW = 0x20,
    PRINTABLE_HIGH = 0x7E,
    NIBBLE_BASE = 10,
    NIBBLE_SHIFT = 4
};

static const uint8_t HOOKSIG_NIBBLES[16] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
static const uint8_t HOOKSIG_MODE_NAME[] = "hub.mode";
static const uint8_t HOOKSIG_TOKEN_NAME[] = "hub.verify_token";
static const uint8_t HOOKSIG_CHALLENGE_NAME[] = "hub.challenge";
static const uint8_t HOOKSIG_SUBSCRIBE_VALUE[] = "subscribe";

typedef enum {
    HOOKSIG_DECODE_OK = 0,
    HOOKSIG_DECODE_INVALID,
    HOOKSIG_DECODE_TOO_LONG
} hooksig_decode_rc_t;

typedef struct hooksig_scan_t {
    hooksig_bytes_t expected_token;
    hooksig_bytes_t challenge_value;
    hooksig_out_t *out;
    uint8_t *scratch;
    size_t scratch_capacity;
    bool mode_seen;
    bool token_seen;
    bool challenge_seen;
    bool subscribe;
    bool token_match;
} hooksig_scan_t;

static void hooksig_wipe(volatile uint8_t *bytes, size_t length) {
    for (size_t index = 0; index < length; index++) {
        bytes[index] = 0;
    }
}

static bool hooksig_equals(hooksig_bytes_t left, hooksig_bytes_t right) {
    return left.length == right.length && (left.length == 0 || memcmp(left.bytes, right.bytes, left.length) == 0);
}

static int32_t hooksig_hex_digit(uint8_t byte) {
    if (byte >= '0' && byte <= '9') {
        return (int32_t)(byte - '0');
    }
    if (byte >= 'a' && byte <= 'f') {
        return (int32_t)(byte - 'a') + NIBBLE_BASE;
    }
    if (byte >= 'A' && byte <= 'F') {
        return (int32_t)(byte - 'A') + NIBBLE_BASE;
    }
    return -1;
}

static size_t hooksig_decode_byte(hooksig_bytes_t encoded, size_t position, uint8_t *value) {
    uint8_t byte = encoded.bytes[position];
    if (byte != '%') {
        *value = byte;
        return 1;
    }
    if (encoded.length - position < ESCAPE_BYTES) {
        return 0;
    }
    int32_t high = hooksig_hex_digit(encoded.bytes[position + 1]);
    int32_t low = hooksig_hex_digit(encoded.bytes[position + ESCAPE_BYTES - 1]);
    if (high < 0 || low < 0) {
        return 0;
    }
    uint8_t assembled = HOOKSIG_NIBBLES[(uint32_t)high];
    assembled <<= NIBBLE_SHIFT;
    assembled |= HOOKSIG_NIBBLES[(uint32_t)low];
    *value = assembled;
    return ESCAPE_BYTES;
}

static hooksig_decode_rc_t hooksig_percent_decode(hooksig_bytes_t encoded, uint8_t *output, size_t capacity,
                                                   size_t *decoded_length) {
    size_t position = 0;
    size_t count = 0;
    bool overflow = false;
    while (position < encoded.length) {
        uint8_t value = 0;
        size_t step = hooksig_decode_byte(encoded, position, &value);
        if (step == 0) return HOOKSIG_DECODE_INVALID;
        if (count >= capacity) {
            overflow = true;
        } else {
            output[count] = value;
        }
        count++;
        position += step;
    }
    if (overflow) return HOOKSIG_DECODE_TOO_LONG;
    *decoded_length = count;
    return HOOKSIG_DECODE_OK;
}

static bool hooksig_printable(hooksig_bytes_t value) {
    for (size_t index = 0; index < value.length; index++) {
        uint8_t byte = value.bytes[index];
        if (byte < PRINTABLE_LOW || byte > PRINTABLE_HIGH) {
            return false;
        }
    }
    return true;
}

static bool hooksig_token_equal(hooksig_bytes_t token, hooksig_bytes_t expected) {
    uint32_t difference = token.length == expected.length ? 0u : 1u;
    for (size_t index = 0; index < HOOKSIG_TOKEN_MAX; index++) {
        uint8_t left = index < token.length ? token.bytes[index] : 0;
        uint8_t right = index < expected.length ? expected.bytes[index] : 0;
        difference |= (uint32_t)(left ^ right);
    }
    return difference == 0;
}

static bool hooksig_name_is(hooksig_bytes_t name, const uint8_t *literal, size_t length) {
    hooksig_bytes_t wanted = {literal, length};
    return hooksig_equals(name, wanted);
}

static bool hooksig_bad_arguments(hooksig_bytes_t query, hooksig_bytes_t expected_token, const hooksig_out_t *out) {
    if (query.bytes == NULL && query.length > 0) return true;
    if (expected_token.bytes == NULL && expected_token.length > 0) return true;
    if (out == NULL) return true;
    return out->bytes == NULL && out->capacity > 0;
}

static size_t hooksig_find_byte(hooksig_bytes_t bytes, size_t start, size_t limit, uint8_t wanted) {
    size_t end = limit < bytes.length ? limit : bytes.length;
    size_t position = start;
    while (position < end && bytes.bytes[position] != wanted) {
        position++;
    }
    return position;
}

static bool hooksig_name_seen_before(hooksig_bytes_t query, size_t segment_start, hooksig_bytes_t name) {
    size_t position = 0;
    while (position < segment_start) {
        size_t end = hooksig_find_byte(query, position, query.length, '&');
        size_t equals = hooksig_find_byte(query, position, end, '=');
        hooksig_bytes_t previous = {query.bytes + position, equals - position};
        if (hooksig_equals(previous, name)) return true;
        position = end + 1;
    }
    return false;
}

static hooksig_scan_t hooksig_make_context(hooksig_bytes_t expected_token, hooksig_out_t *out, uint8_t *scratch,
                                            size_t capacity) {
    hooksig_scan_t context = {0};
    context.expected_token = expected_token;
    context.out = out;
    context.scratch = scratch;
    context.scratch_capacity = capacity;
    return context;
}

static hooksig_rc_t hooksig_handle_mode(hooksig_bytes_t decoded, hooksig_decode_rc_t status,
                                        hooksig_scan_t *context) {
    context->mode_seen = true;
    context->subscribe = status == HOOKSIG_DECODE_OK && decoded.length == sizeof HOOKSIG_SUBSCRIBE_VALUE - 1 &&
                         memcmp(decoded.bytes, HOOKSIG_SUBSCRIBE_VALUE, decoded.length) == 0;
    return HOOKSIG_OK;
}

static hooksig_rc_t hooksig_handle_token(hooksig_bytes_t decoded, hooksig_decode_rc_t status,
                                         hooksig_scan_t *context) {
    if (status != HOOKSIG_DECODE_OK || decoded.length > HOOKSIG_TOKEN_MAX) return HOOKSIG_TOO_LONG;
    context->token_seen = true;
    context->token_match = hooksig_token_equal(decoded, context->expected_token);
    return HOOKSIG_OK;
}

static hooksig_rc_t hooksig_handle_challenge(hooksig_bytes_t encoded, hooksig_bytes_t decoded,
                                             hooksig_decode_rc_t status, hooksig_scan_t *context) {
    if (status != HOOKSIG_DECODE_OK || decoded.length > HOOKSIG_CHALLENGE_MAX) return HOOKSIG_TOO_LONG;
    if (!hooksig_printable(decoded)) return HOOKSIG_BAD_BYTES;
    if (decoded.length > context->out->capacity) return HOOKSIG_TOO_LONG;
    context->challenge_seen = true;
    context->challenge_value = encoded;
    return HOOKSIG_OK;
}

static hooksig_rc_t hooksig_handle_value(hooksig_bytes_t name, hooksig_bytes_t value, hooksig_scan_t *context) {
    hooksig_bytes_t decoded = {NULL, 0};
    hooksig_decode_rc_t status =
        hooksig_percent_decode(value, context->scratch, context->scratch_capacity, &decoded.length);
    if (status == HOOKSIG_DECODE_INVALID) return HOOKSIG_BAD_BYTES;
    if (status != HOOKSIG_DECODE_OK) decoded.bytes = NULL; else decoded.bytes = context->scratch;
    if (hooksig_name_is(name, HOOKSIG_MODE_NAME, sizeof HOOKSIG_MODE_NAME - 1)) {
        return hooksig_handle_mode(decoded, status, context);
    }
    if (hooksig_name_is(name, HOOKSIG_TOKEN_NAME, sizeof HOOKSIG_TOKEN_NAME - 1)) {
        return hooksig_handle_token(decoded, status, context);
    }
    if (hooksig_name_is(name, HOOKSIG_CHALLENGE_NAME, sizeof HOOKSIG_CHALLENGE_NAME - 1)) {
        return hooksig_handle_challenge(value, decoded, status, context);
    }
    return HOOKSIG_OK;
}

static hooksig_rc_t hooksig_handle_segment(hooksig_bytes_t query, size_t start, hooksig_bytes_t segment,
                                           hooksig_scan_t *context) {
    if (segment.length == 0) return HOOKSIG_BAD_BYTES;
    size_t equals = hooksig_find_byte(segment, 0, segment.length, '=');
    if (equals == segment.length || equals == 0) return HOOKSIG_BAD_BYTES;
    hooksig_bytes_t name = {segment.bytes, equals};
    if (hooksig_name_seen_before(query, start, name)) return HOOKSIG_REPEATED;
    hooksig_bytes_t value = {segment.bytes + equals + 1, segment.length - equals - 1};
    return hooksig_handle_value(name, value, context);
}

static hooksig_rc_t hooksig_scan_query(hooksig_bytes_t query, hooksig_scan_t *context) {
    size_t position = 0;
    while (position < query.length) {
        size_t end = hooksig_find_byte(query, position, query.length, '&');
        hooksig_bytes_t segment = {query.bytes + position, end - position};
        hooksig_rc_t result = hooksig_handle_segment(query, position, segment, context);
        if (result != HOOKSIG_OK) return result;
        if (end == query.length) return HOOKSIG_OK;
        position = end + 1;
        if (position == query.length) return HOOKSIG_BAD_BYTES;
    }
    return HOOKSIG_OK;
}

static hooksig_rc_t hooksig_finish_handshake(hooksig_scan_t *context) {
    if (!context->mode_seen || !context->token_seen || !context->challenge_seen) return HOOKSIG_MISSING;
    if (!context->subscribe) return HOOKSIG_NOT_SUBSCRIBE;
    if (!context->token_match) return HOOKSIG_TOKEN_MISMATCH;
    size_t length = 0;
    hooksig_decode_rc_t status =
        hooksig_percent_decode(context->challenge_value, context->scratch, context->scratch_capacity, &length);
    if (status != HOOKSIG_DECODE_OK) return HOOKSIG_BAD_BYTES;
    if (length > context->out->capacity) return HOOKSIG_TOO_LONG;
    if (length > 0) memcpy(context->out->bytes, context->scratch, length);
    context->out->length = length;
    return HOOKSIG_ANSWER;
}

hooksig_rc_t hooksig_challenge(hooksig_bytes_t query, hooksig_bytes_t expected_token, hooksig_out_t *out) {
    if (query.length > HOOKSIG_QUERY_MAX || expected_token.length > HOOKSIG_TOKEN_MAX) return HOOKSIG_TOO_LONG;
    if (hooksig_bad_arguments(query, expected_token, out)) return HOOKSIG_BAD_BYTES;
    if (query.length == 0) return HOOKSIG_MISSING;
    uint8_t scratch[HOOKSIG_TOKEN_MAX];
    hooksig_scan_t context = hooksig_make_context(expected_token, out, scratch, sizeof scratch);
    hooksig_rc_t result = hooksig_scan_query(query, &context);
    if (result == HOOKSIG_OK) result = hooksig_finish_handshake(&context);
    hooksig_wipe(scratch, sizeof scratch);
    return result;
}
