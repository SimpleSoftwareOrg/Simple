#include "lib/fmt/wsframe/wsframe.h"

#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/base/core/narrow.h"
#include "lib/fmt/wsframe/src/wsframe_sha1.h"

enum {
    WSFRAME_FOLD_OFFSET = 32,
    WSFRAME_HTAB = 9,
    WSFRAME_SPACE = 32,
    WSFRAME_KEY_DATA_CHARS = 22,
    WSFRAME_KEY_PAD_MASK = 0x0F,
    WSFRAME_BASE64_LAST_PAIR = 18,
    WSFRAME_BASE64_LOWER_BASE = 26,
    WSFRAME_BASE64_DIGIT_BASE = 52,
    WSFRAME_BASE64_PLUS_VALUE = 62,
    WSFRAME_BASE64_SLASH_VALUE = 63,
    WSFRAME_BASE64_GROUP_BYTES = 3,
    WSFRAME_BASE64_CHARS_PER_GROUP = 4,
    WSFRAME_BASE64_TAIL_CHARS = 3,
    WSFRAME_BASE64_SEXTET_BITS = 6,
    WSFRAME_BASE64_SEXTET_MASK = 63
};

static const char WSFRAME_GUID[] = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
static const char WSFRAME_UPGRADE_TOKEN[] = "websocket";
static const char WSFRAME_CONNECTION_TOKEN[] = "upgrade";
static const char WSFRAME_TOKEN_SIGNS[] = "!#$%&'*+-.^_`|~";
static const uint8_t WSFRAME_BASE64_TABLE[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static const char WSFRAME_REPLY_PREFIX[] =
    "HTTP/1.1 101 Switching Protocols\r\n"
    "Upgrade: websocket\r\n"
    "Connection: Upgrade\r\n"
    "Sec-WebSocket-Accept: ";
static const char WSFRAME_REPLY_SUFFIX[] = "\r\n\r\n";

_Static_assert(sizeof WSFRAME_REPLY_PREFIX - 1u + WSFRAME_ACCEPT_BASE64_BYTES + sizeof WSFRAME_REPLY_SUFFIX - 1u ==
                   WSFRAME_HANDSHAKE_REPLY_BYTES,
               "reply length must equal 129 bytes");

static bool is_ows(unsigned char byte) {
    return byte == WSFRAME_SPACE || byte == WSFRAME_HTAB;
}

static core_str_t trim_ows(core_str_t value) {
    size_t start = 0u;
    size_t stop = value.len;
    while (start < stop && is_ows((unsigned char)value.ptr[start])) {
        start++;
    }
    while (stop > start && is_ows((unsigned char)value.ptr[stop - 1u])) {
        stop--;
    }
    return (core_str_t){.ptr = start == stop ? NULL : value.ptr + start, .len = stop - start};
}

static unsigned char fold_lower(unsigned char byte) {
    if (byte >= 'A' && byte <= 'Z') {
        return core_at_most_u8((uint64_t)byte + WSFRAME_FOLD_OFFSET, UINT8_MAX);
    }
    return byte;
}

static bool is_token_byte(unsigned char byte) {
    unsigned char folded = fold_lower(byte);
    if ((byte >= '0' && byte <= '9') || (folded >= 'a' && folded <= 'z')) {
        return true;
    }
    for (size_t index = 0u; index + 1u < sizeof WSFRAME_TOKEN_SIGNS; index++) {
        if ((unsigned char)WSFRAME_TOKEN_SIGNS[index] == byte) {
            return true;
        }
    }
    return false;
}

static bool equal_folded(core_str_t value, const char *wanted, size_t wanted_len) {
    if (value.len != wanted_len) {
        return false;
    }
    for (size_t index = 0u; index < wanted_len; index++) {
        if (fold_lower((unsigned char)value.ptr[index]) != fold_lower((unsigned char)wanted[index])) {
            return false;
        }
    }
    return true;
}

static bool token_segment_ok(core_str_t segment, const char *wanted, size_t wanted_len, bool *matched) {
    core_str_t trimmed = trim_ows(segment);
    if (trimmed.len == 0u) {
        return true;
    }
    for (size_t index = 0u; index < trimmed.len; index++) {
        if (!is_token_byte((unsigned char)trimmed.ptr[index])) {
            return false;
        }
    }
    if (equal_folded(trimmed, wanted, wanted_len)) {
        *matched = true;
    }
    return true;
}

static bool token_list_has(core_str_t value, const char *wanted, size_t wanted_len) {
    bool matched = false;
    size_t start = 0u;
    if (value.len == 0u) {
        return false;
    }
    for (size_t index = 0u; index <= value.len; index++) {
        if (index < value.len && value.ptr[index] != ',') {
            continue;
        }
        core_str_t segment = {.ptr = value.ptr + start, .len = index - start};
        if (!token_segment_ok(segment, wanted, wanted_len, &matched)) {
            return false;
        }
        start = index + 1u;
    }
    return matched;
}

static int32_t base64_value(unsigned char byte) {
    if (byte >= 'A' && byte <= 'Z') {
        return (int32_t)(byte - 'A');
    }
    if (byte >= 'a' && byte <= 'z') {
        return (int32_t)(byte - 'a') + WSFRAME_BASE64_LOWER_BASE;
    }
    if (byte >= '0' && byte <= '9') {
        return (int32_t)(byte - '0') + WSFRAME_BASE64_DIGIT_BASE;
    }
    if (byte == '+') {
        return WSFRAME_BASE64_PLUS_VALUE;
    }
    return byte == '/' ? WSFRAME_BASE64_SLASH_VALUE : -1;
}

static bool valid_key(core_str_t key) {
    if (key.len != WSFRAME_KEY_BASE64_BYTES) {
        return false;
    }
    if (key.ptr[WSFRAME_KEY_DATA_CHARS] != '=' || key.ptr[WSFRAME_KEY_DATA_CHARS + 1u] != '=') {
        return false;
    }
    for (size_t index = 0u; index < WSFRAME_KEY_DATA_CHARS; index++) {
        if (base64_value((unsigned char)key.ptr[index]) < 0) {
            return false;
        }
    }
    return (base64_value((unsigned char)key.ptr[WSFRAME_KEY_DATA_CHARS - 1u]) & WSFRAME_KEY_PAD_MASK) == 0;
}

static void encode_base64_group(uint32_t triple, uint8_t out[WSFRAME_BASE64_CHARS_PER_GROUP], uint32_t count) {
    for (uint32_t digit = 0u; digit < count; digit++) {
        uint32_t shift = (WSFRAME_BASE64_CHARS_PER_GROUP - 1u - digit) * WSFRAME_BASE64_SEXTET_BITS;
        out[digit] = WSFRAME_BASE64_TABLE[(triple >> shift) & WSFRAME_BASE64_SEXTET_MASK];
    }
}

static void encode_base64_20(const uint8_t digest[WSFRAME_SHA1_DIGEST_BYTES], uint8_t out[WSFRAME_ACCEPT_BASE64_BYTES]) {
    size_t write_pos = 0u;
    for (size_t index = 0u; index < WSFRAME_BASE64_LAST_PAIR; index += WSFRAME_BASE64_GROUP_BYTES) {
        uint32_t triple = 0u;
        for (size_t byte_pos = 0u; byte_pos < WSFRAME_BASE64_GROUP_BYTES; byte_pos++) {
            triple = (triple << CORE_BITS_OF_BYTE) | digest[index + byte_pos];
        }
        encode_base64_group(triple, out + write_pos, WSFRAME_BASE64_CHARS_PER_GROUP);
        write_pos += WSFRAME_BASE64_CHARS_PER_GROUP;
    }
    uint32_t tail = ((uint32_t)digest[WSFRAME_BASE64_LAST_PAIR] << CORE_BITS_OF_16) |
                    ((uint32_t)digest[WSFRAME_BASE64_LAST_PAIR + 1u] << CORE_BITS_OF_BYTE);
    encode_base64_group(tail, out + write_pos, WSFRAME_BASE64_TAIL_CHARS);
    out[write_pos + WSFRAME_BASE64_TAIL_CHARS] = '=';
}

static bool str_valid(core_str_t value) {
    return value.len == 0u || value.ptr != NULL;
}

static bool request_ptrs_valid(const wsframe_request *request, core_str_t allowed_origin) {
    return str_valid(request->upgrade) && str_valid(request->connection) && str_valid(request->key) &&
           str_valid(request->version) && str_valid(request->origin) && str_valid(allowed_origin);
}

static wsframe_handshake_rc validate_request(const wsframe_request *request, core_str_t allowed_origin, core_str_t *clean_key) {
    core_str_t key = trim_ows(request->key);
    if (!token_list_has(trim_ows(request->upgrade), WSFRAME_UPGRADE_TOKEN, sizeof WSFRAME_UPGRADE_TOKEN - 1u)) {
        return WSFRAME_HANDSHAKE_BAD_UPGRADE;
    }
    if (!token_list_has(trim_ows(request->connection), WSFRAME_CONNECTION_TOKEN, sizeof WSFRAME_CONNECTION_TOKEN - 1u)) {
        return WSFRAME_HANDSHAKE_BAD_CONNECTION;
    }
    if (!core_str_eq(trim_ows(request->version), core_str_from_cstr("13"))) {
        return WSFRAME_HANDSHAKE_BAD_VERSION;
    }
    if (!valid_key(key)) {
        return WSFRAME_HANDSHAKE_BAD_KEY;
    }
    if (allowed_origin.len == 0u || !core_str_eq(trim_ows(request->origin), allowed_origin)) {
        return WSFRAME_HANDSHAKE_BAD_ORIGIN;
    }
    *clean_key = key;
    return WSFRAME_HANDSHAKE_OK;
}

static void write_reply(core_str_t key, uint8_t *out) {
    wsframe_sha1_state state;
    uint8_t digest[WSFRAME_SHA1_DIGEST_BYTES];
    size_t prefix_len = sizeof WSFRAME_REPLY_PREFIX - 1u;
    size_t suffix_len = sizeof WSFRAME_REPLY_SUFFIX - 1u;
    wsframe_sha1_init(&state);
    wsframe_sha1_update(&state, (const uint8_t *)key.ptr, key.len);
    wsframe_sha1_update(&state, (const uint8_t *)WSFRAME_GUID, sizeof WSFRAME_GUID - 1u);
    wsframe_sha1_finish(&state, digest);
    memcpy(out, WSFRAME_REPLY_PREFIX, prefix_len);
    encode_base64_20(digest, out + prefix_len);
    memcpy(out + prefix_len + WSFRAME_ACCEPT_BASE64_BYTES, WSFRAME_REPLY_SUFFIX, suffix_len);
}

wsframe_handshake_rc wsframe_handshake(const wsframe_request *request, core_str_t allowed_origin, uint8_t *out, size_t out_cap) {
    core_str_t clean_key = {NULL, 0u};
    wsframe_handshake_rc status;
    if (request == NULL || out == NULL || !request_ptrs_valid(request, allowed_origin)) {
        return WSFRAME_HANDSHAKE_BAD_ARG;
    }
    status = validate_request(request, allowed_origin, &clean_key);
    if (status != WSFRAME_HANDSHAKE_OK) {
        return status;
    }
    if (out_cap < WSFRAME_HANDSHAKE_REPLY_BYTES) {
        return WSFRAME_HANDSHAKE_NO_ROOM;
    }
    write_reply(clean_key, out);
    return WSFRAME_HANDSHAKE_OK;
}
