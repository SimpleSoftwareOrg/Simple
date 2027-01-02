#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/blobs/blobs.h"
#include "lib/drv/https/blobenc/https_blobenc.h"
#include "lib/fmt/jutf8/jutf8.h"

enum {
    HBLOB_PLAIN_FIRST = 0x20,
    HBLOB_NIBBLE_BITS = 4,
    HBLOB_NIBBLE_MASK = 0x0F,
    HBLOB_BYTE_BITS = 8,
    HBLOB_B64_BYTES = 3,
    HBLOB_B64_CHARS = 4,
    HBLOB_B64_MASK = 0x3F,
    HBLOB_B64_SHIFT_STEP = 6,
    HBLOB_B64_FIRST_SHIFT = 18
};

static const char hblob_b64_chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static const char hblob_hex_lower[] = "0123456789abcdef";
static const char hblob_hex_upper[] = "0123456789ABCDEF";
static void *(*const volatile hblob_wipe_with)(void *, int, size_t) = memset;

static void hblob_wipe(void *bytes, size_t len) {
    if (bytes != NULL && len > 0) (void)hblob_wipe_with(bytes, 0, len);
}

bool https_blob_put_bytes(https_blob_sink *sink, const unsigned char *data, size_t len) {
    if (len > sink->limit - sink->used) return false;
    if (len > 0) memcpy(sink->bytes + sink->used, data, len);
    sink->used += len;
    return true;
}

static bool hblob_put_json_byte(https_blob_sink *sink, unsigned char symbol) {
    if (symbol == '"' || symbol == '\\') {
        const unsigned char escaped[] = {'\\', symbol};
        return https_blob_put_bytes(sink, escaped, sizeof escaped);
    }
    if (symbol >= HBLOB_PLAIN_FIRST) return https_blob_put_bytes(sink, &symbol, 1);
    const unsigned char high = (unsigned char)hblob_hex_lower[symbol >> HBLOB_NIBBLE_BITS];
    const unsigned char low = (unsigned char)hblob_hex_lower[symbol & HBLOB_NIBBLE_MASK];
    const unsigned char escaped[] = {'\\', 'u', '0', '0', high, low};
    return https_blob_put_bytes(sink, escaped, sizeof escaped);
}

static https_blob_rc hblob_encode_json(core_str_t source, https_blob_sink *sink) {
    const unsigned char *bytes = (const unsigned char *)source.ptr;
    size_t offset = 0;
    while (offset < source.len) {
        size_t seq_len = json_utf8_seq_len(bytes + offset, source.len - offset);
        if (seq_len == 0) return HTTPS_BLOB_INVALID_UTF8;
        if (seq_len == 1) {
            if (!hblob_put_json_byte(sink, bytes[offset])) return HTTPS_BLOB_TOO_LONG;
        } else if (!https_blob_put_bytes(sink, bytes + offset, seq_len)) return HTTPS_BLOB_TOO_LONG;
        offset += seq_len;
    }
    return HTTPS_BLOB_OK;
}

static void hblob_put_b64_group(https_blob_sink *sink, const unsigned char *bytes, size_t present) {
    uint32_t bits = 0;
    for (uint32_t index = 0; index < HBLOB_B64_BYTES; index++) {
        bits = (bits << HBLOB_BYTE_BITS) | (index < present ? bytes[index] : 0u);
    }
    for (uint32_t index = 0; index < HBLOB_B64_CHARS; index++) {
        uint32_t shift = HBLOB_B64_FIRST_SHIFT - index * HBLOB_B64_SHIFT_STEP;
        unsigned char symbol = index <= present ? (unsigned char)hblob_b64_chars[(bits >> shift) & HBLOB_B64_MASK] : '=';
        sink->bytes[sink->used] = symbol;
        sink->used++;
    }
    hblob_wipe(&bits, sizeof bits);
}

static https_blob_rc hblob_encode_base64(core_str_t source, https_blob_sink *sink) {
    const unsigned char *bytes = (const unsigned char *)source.ptr;
    uint64_t groups = ((uint64_t)source.len + HBLOB_B64_BYTES - 1u) / HBLOB_B64_BYTES;
    if (source.len == 0) return HTTPS_BLOB_OK;
    if (groups * HBLOB_B64_CHARS > sink->limit - sink->used) return HTTPS_BLOB_TOO_LONG;
    for (size_t offset = 0; offset < source.len; offset += HBLOB_B64_BYTES) {
        size_t left = source.len - offset;
        hblob_put_b64_group(sink, bytes + offset, left < HBLOB_B64_BYTES ? left : HBLOB_B64_BYTES);
    }
    return HTTPS_BLOB_OK;
}

static bool hblob_unreserved(unsigned char symbol) {
    if ((symbol >= 'A' && symbol <= 'Z') || (symbol >= 'a' && symbol <= 'z')) return true;
    if (symbol >= '0' && symbol <= '9') return true;
    return symbol == '-' || symbol == '.' || symbol == '_' || symbol == '~';
}

static https_blob_rc hblob_encode_url(core_str_t source, https_blob_sink *sink) {
    const unsigned char *bytes = (const unsigned char *)source.ptr;
    for (size_t offset = 0; offset < source.len; offset++) {
        unsigned char symbol = bytes[offset];
        if (hblob_unreserved(symbol)) {
            if (!https_blob_put_bytes(sink, &symbol, 1)) return HTTPS_BLOB_TOO_LONG;
            continue;
        }
        const unsigned char high = (unsigned char)hblob_hex_upper[symbol >> HBLOB_NIBBLE_BITS];
        const unsigned char low = (unsigned char)hblob_hex_upper[symbol & HBLOB_NIBBLE_MASK];
        const unsigned char triple[] = {'%', high, low};
        if (!https_blob_put_bytes(sink, triple, sizeof triple)) return HTTPS_BLOB_TOO_LONG;
    }
    return HTTPS_BLOB_OK;
}

https_blob_rc https_encode_blob(uint8_t encoding, core_str_t source, https_blob_sink *sink) {
    if (sink == NULL || sink->used > sink->limit || (sink->bytes == NULL && sink->limit > 0)) return HTTPS_BLOB_MALFORMED;
    if (source.ptr == NULL && source.len > 0) return HTTPS_BLOB_MALFORMED;
    if (encoding == OUTCALL_BLOB_ENC_JSON_STRING) return hblob_encode_json(source, sink);
    if (encoding == OUTCALL_BLOB_ENC_BASE64) return hblob_encode_base64(source, sink);
    if (encoding == OUTCALL_BLOB_ENC_URLENCODED) return hblob_encode_url(source, sink);
    return HTTPS_BLOB_MALFORMED;
}

static bool hblob_unused_zero(const outcall_request_blobs *fixed, uint8_t index) {
    const uint8_t *hash = fixed->blob_hash + (size_t)index * OUTCALL_HASH_BYTES;
    if (fixed->blob_encoding[index] != 0 || fixed->blob_bytes[index] != 0 || fixed->blob_place[index] != 0) {
        return false;
    }
    for (size_t offset = 0; offset < OUTCALL_HASH_BYTES; offset++) {
        if (hash[offset] != 0) return false;
    }
    return true;
}

typedef struct hblob_refs {
    uint32_t previous_body;
    uint8_t path_count;
} hblob_refs;

static bool hblob_path_ref_ok(const outcall_request_blobs *fixed, uint8_t index, hblob_refs *refs) {
    if (refs->path_count >= 1) return false;
    refs->path_count++;
    if (fixed->blob_bytes[index] < 1 || fixed->blob_bytes[index] > OUTCALL_PATH_SEGMENT_MAX) return false;
    return fixed->blob_place[index] <= fixed->path_bytes;
}

static bool hblob_active_ok(const outcall_request_blobs *fixed, uint8_t index, hblob_refs *refs) {
    uint8_t encoding = fixed->blob_encoding[index];
    uint32_t place = fixed->blob_place[index];
    if (encoding < OUTCALL_BLOB_ENC_JSON_STRING || encoding > OUTCALL_BLOB_ENC_MAX) return false;
    if (fixed->blob_bytes[index] > BLOBS_BYTES_MAX) return false;
    if (encoding == OUTCALL_BLOB_ENC_PATH_SEGMENT) return hblob_path_ref_ok(fixed, index, refs);
    if (place > fixed->body_bytes || place < refs->previous_body) return false;
    refs->previous_body = place;
    return true;
}

bool https_blobs_valid(const outcall_request_blobs *fixed) {
    hblob_refs refs = {0};
    if (fixed == NULL || fixed->blob_count > OUTCALL_BLOB_PARTS_MAX) return false;
    if (fixed->reserved[0] != 0 || fixed->reserved[1] != 0) return false;
    for (uint8_t index = 0; index < OUTCALL_BLOB_PARTS_MAX; index++) {
        bool valid = index >= fixed->blob_count ? hblob_unused_zero(fixed, index) : hblob_active_ok(fixed, index, &refs);
        if (!valid) return false;
    }
    return true;
}

static bool hblob_path_dots_bad(core_str_t segment) {
    return core_str_eq(segment, core_str_from_cstr(".")) || core_str_eq(segment, core_str_from_cstr(".."));
}

bool https_blob_path_segment_ok(core_str_t segment) {
    if (segment.ptr == NULL) return false;
    if (segment.len < 1 || segment.len > OUTCALL_PATH_SEGMENT_MAX) return false;
    if (hblob_path_dots_bad(segment)) return false;
    for (size_t index = 0; index < segment.len; index++) {
        if (!hblob_unreserved((unsigned char)segment.ptr[index])) return false;
    }
    return true;
}
