#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/https/src/https_internal.h"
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
    HBLOB_B64_FIRST_SHIFT = 18,
    HBLOB_JSON_CTRL_LEN = 6,
    HBLOB_PCT_LEN = 3
};

static const char hblob_b64_chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static const char hblob_hex_lower[] = "0123456789abcdef";
static const char hblob_hex_upper[] = "0123456789ABCDEF";

static bool hblob_put_bytes(https_blob_sink *sink, const unsigned char *data, size_t len) {
    if (len > sink->limit - sink->used) return false;
    if (len > 0) memcpy(sink->bytes + sink->used, data, len);
    sink->used += len;
    return true;
}

static bool hblob_put_json_byte(https_blob_sink *sink, unsigned char symbol) {
    unsigned char escaped[HBLOB_JSON_CTRL_LEN];
    if (symbol == '"' || symbol == '\\') {
        escaped[0] = '\\';
        escaped[1] = symbol;
        return hblob_put_bytes(sink, escaped, 2);
    }
    if (symbol >= HBLOB_PLAIN_FIRST) return hblob_put_bytes(sink, &symbol, 1);
    escaped[0] = '\\';
    escaped[1] = 'u';
    escaped[2] = '0';
    escaped[3] = '0';
    escaped[4] = (unsigned char)hblob_hex_lower[symbol >> HBLOB_NIBBLE_BITS];
    escaped[5] = (unsigned char)hblob_hex_lower[symbol & HBLOB_NIBBLE_MASK];
    return hblob_put_bytes(sink, escaped, HBLOB_JSON_CTRL_LEN);
}

static https_blob_rc hblob_encode_json(core_str_t source, https_blob_sink *sink) {
    const unsigned char *bytes = (const unsigned char *)source.ptr;
    size_t offset = 0;
    while (offset < source.len) {
        size_t seq_len = json_utf8_seq_len(bytes + offset, source.len - offset);
        if (seq_len == 0) return HTTPS_BLOB_INVALID_UTF8;
        if (seq_len == 1) {
            if (!hblob_put_json_byte(sink, bytes[offset])) return HTTPS_BLOB_TOO_LONG;
        } else if (!hblob_put_bytes(sink, bytes + offset, seq_len)) return HTTPS_BLOB_TOO_LONG;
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
    https_wipe(&bits, sizeof bits);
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
    unsigned char triple[HBLOB_PCT_LEN];
    for (size_t offset = 0; offset < source.len; offset++) {
        unsigned char symbol = bytes[offset];
        if (hblob_unreserved(symbol)) {
            if (!hblob_put_bytes(sink, &symbol, 1)) return HTTPS_BLOB_TOO_LONG;
            continue;
        }
        triple[0] = '%';
        triple[1] = (unsigned char)hblob_hex_upper[symbol >> HBLOB_NIBBLE_BITS];
        triple[2] = (unsigned char)hblob_hex_upper[symbol & HBLOB_NIBBLE_MASK];
        if (!hblob_put_bytes(sink, triple, HBLOB_PCT_LEN)) return HTTPS_BLOB_TOO_LONG;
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

static bool hblob_active_ok(const outcall_request_blobs *fixed, uint8_t index, uint32_t *previous) {
    uint8_t encoding = fixed->blob_encoding[index];
    uint32_t place = fixed->blob_place[index];
    if (encoding < OUTCALL_BLOB_ENC_JSON_STRING || encoding > OUTCALL_BLOB_ENC_MAX) return false;
    if (fixed->blob_bytes[index] > BLOBS_BYTES_MAX || place > fixed->body_bytes) return false;
    if (place < *previous) return false;
    *previous = place;
    return true;
}

bool https_blobs_valid(const outcall_request_blobs *fixed) {
    uint32_t previous = 0;
    if (fixed == NULL || fixed->blob_count > OUTCALL_BLOB_PARTS_MAX) return false;
    if (fixed->reserved[0] != 0 || fixed->reserved[1] != 0) return false;
    for (uint8_t index = 0; index < OUTCALL_BLOB_PARTS_MAX; index++) {
        bool valid = index >= fixed->blob_count ? hblob_unused_zero(fixed, index) : hblob_active_ok(fixed, index, &previous);
        if (!valid) return false;
    }
    return true;
}

static uint32_t hblob_sub_u32(uint32_t left, size_t spent) {
    for (uint32_t step = CRED_BODY_MAX; step > 0; step >>= 1) {
        if (step <= spent && step <= left) {
            spent -= step;
            left -= step;
        }
    }
    return left;
}

static cred_rc hblob_take_chunk(https_fill_job *job, core_str_t chunk, https_blob_sink *sink, uint32_t *left) {
    cred_rc verdict;
    core_str_t filled_slice;
    if (chunk.len == 0) return CRED_OK;
    if (*left == 0) return CRED_TOO_LONG;
    job->most = *left;
    verdict = https_fill_chunk(job, chunk);
    if (verdict != CRED_OK) return verdict;
    filled_slice = job->filled->outputs[HTTPS_OUT_BODY];
    if (filled_slice.len > CRED_BODY_MAX || filled_slice.len > *left) return CRED_TOO_LONG;
    if (filled_slice.len > sink->limit - sink->used) {
        job->filled->blob_rc = HTTPS_BLOB_TOO_LONG;
    } else {
        (void)hblob_put_bytes(sink, (const unsigned char *)filled_slice.ptr, filled_slice.len);
        *left = hblob_sub_u32(*left, filled_slice.len);
    }
    https_wipe(job->driver->work + HTTPS_PATH_REGION + HTTPS_AUTH_REGION, HTTPS_BODY_REGION);
    job->filled->outputs[HTTPS_OUT_BODY] = (core_str_t){NULL, 0};
    return CRED_OK;
}

static https_blob_rc hblob_take_blob(https *driver, const outcall_request_blobs *fixed, uint8_t index, https_blob_sink *sink) {
    uint32_t actual = 0;
    const uint8_t *hash = fixed->blob_hash + (size_t)index * OUTCALL_HASH_BYTES;
    const unsigned char *window = blobs_window(driver->config.blobs, hash, &actual);
    if (window == NULL) return HTTPS_BLOB_MISSING;
    if (actual != fixed->blob_bytes[index]) return HTTPS_BLOB_LENGTH;
    return https_encode_blob(fixed->blob_encoding[index], (core_str_t){(const char *)window, actual}, sink);
}

typedef struct hblob_cursor {
    https_blob_sink sink;
    uint32_t offset;
    uint32_t left;
} hblob_cursor;

static cred_rc hblob_splice_one(https_fill_job *job, const https_request *request, const outcall_request_blobs *fixed,
                                hblob_cursor *state) {
    uint8_t step = job->filled->name_len;
    uint32_t end = step < fixed->blob_count ? fixed->blob_place[step] : fixed->body_bytes;
    core_str_t chunk = {.ptr = end > state->offset ? request->body.ptr + state->offset : NULL,
                        .len = end - state->offset};
    cred_rc verdict;
    state->offset = end;
    verdict = hblob_take_chunk(job, chunk, &state->sink, &state->left);
    if (verdict != CRED_OK || job->filled->blob_rc != HTTPS_BLOB_OK) return verdict;
    if (step < fixed->blob_count) job->filled->blob_rc = hblob_take_blob(job->driver, fixed, step, &state->sink);
    return CRED_OK;
}

static cred_rc hblob_splice_all(https_fill_job *job, const https_request *request, const outcall_request_blobs *fixed) {
    hblob_cursor state = {.sink = {.bytes = job->driver->answer, .used = 0, .limit = HTTPS_BLOB_BODY_MAX},
                          .offset = 0, .left = CRED_BODY_MAX};
    cred_rc verdict = CRED_OK;
    for (uint8_t step = 0; step <= fixed->blob_count && verdict == CRED_OK; step++) {
        job->filled->name_len = step;
        verdict = hblob_splice_one(job, request, fixed, &state);
        if (job->filled->blob_rc != HTTPS_BLOB_OK) break;
    }
    job->filled->name_len = 0;
    job->filled->body_len = state.sink.used;
    if (verdict == CRED_OK && job->filled->blob_rc == HTTPS_BLOB_OK) {
        job->filled->outputs[HTTPS_OUT_BODY] = (core_str_t){state.sink.used > 0 ? (const char *)state.sink.bytes : NULL,
                                                            state.sink.used};
    }
    return verdict;
}

cred_rc https_fill_body_blobs(https_fill_job *job, const https_request *request) {
    outcall_request_blobs fixed;
    if (request->raw == NULL) {
        job->filled->blob_rc = HTTPS_BLOB_MALFORMED;
        return CRED_OK;
    }
    memcpy(&fixed, request->raw, sizeof fixed);
    if (!https_blobs_valid(&fixed)) {
        job->filled->blob_rc = HTTPS_BLOB_MALFORMED;
        return CRED_OK;
    }
    if (fixed.blob_count == 0) return https_fill_chunk(job, request->body);
    return hblob_splice_all(job, request, &fixed);
}
