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
    uint8_t slot;
} hblob_cursor;

static cred_rc hblob_splice_body(https_fill_job *job, const https_request *request, const outcall_request_blobs *fixed,
                                 hblob_cursor *state) {
    uint32_t end = fixed->blob_place[state->slot];
    core_str_t chunk = {.ptr = end > state->offset ? request->body.ptr + state->offset : NULL,
                        .len = end - state->offset};
    cred_rc verdict;
    state->offset = end;
    verdict = hblob_take_chunk(job, chunk, &state->sink, &state->left);
    if (verdict != CRED_OK || job->filled->blob_rc != HTTPS_BLOB_OK) return verdict;
    job->filled->blob_rc = hblob_take_blob(job->driver, fixed, state->slot, &state->sink);
    return CRED_OK;
}

static cred_rc hblob_splice_tail(https_fill_job *job, const https_request *request, const outcall_request_blobs *fixed,
                                 hblob_cursor *state) {
    uint32_t end = fixed->body_bytes;
    core_str_t chunk = {.ptr = end > state->offset ? request->body.ptr + state->offset : NULL,
                        .len = end - state->offset};
    state->offset = end;
    return hblob_take_chunk(job, chunk, &state->sink, &state->left);
}

static cred_rc hblob_splice_all(https_fill_job *job, const https_request *request, const outcall_request_blobs *fixed) {
    hblob_cursor state = {.sink = {.bytes = job->driver->answer, .used = 0, .limit = HTTPS_BLOB_BODY_MAX},
                          .offset = 0, .left = CRED_BODY_MAX, .slot = 0};
    cred_rc verdict = CRED_OK;
    for (uint8_t slot = 0; slot < fixed->blob_count && verdict == CRED_OK; slot++) {
        if (fixed->blob_encoding[slot] == OUTCALL_BLOB_ENC_PATH_SEGMENT) continue;
        state.slot = slot;
        verdict = hblob_splice_body(job, request, fixed, &state);
        if (job->filled->blob_rc != HTTPS_BLOB_OK) break;
    }
    if (verdict == CRED_OK && job->filled->blob_rc == HTTPS_BLOB_OK) {
        verdict = hblob_splice_tail(job, request, fixed, &state);
    }
    job->filled->body_len = state.sink.used;
    if (verdict == CRED_OK && job->filled->blob_rc == HTTPS_BLOB_OK) {
        job->filled->outputs[HTTPS_OUT_BODY] =
            (core_str_t){state.sink.used > 0 ? (const char *)state.sink.bytes : NULL, state.sink.used};
    }
    return verdict;
}

static core_str_t hblob_slice(core_str_t source, uint32_t start, uint32_t end) {
    if (end <= start) return (core_str_t){NULL, 0};
    return (core_str_t){.ptr = source.ptr + start, .len = end - start};
}

static bool hblob_segment_byte_ok(unsigned char byte) {
    if ((byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z')) return true;
    if (byte >= '0' && byte <= '9') return true;
    return byte == '-' || byte == '.' || byte == '_' || byte == '~';
}

static bool hblob_path_dots_bad(core_str_t segment) {
    if (segment.len == 1) return segment.ptr[0] == '.';
    return segment.len == 2 && segment.ptr[0] == '.' && segment.ptr[1] == '.';
}

static bool hblob_path_segment_ok(core_str_t segment) {
    if (segment.ptr == NULL) return false;
    if (segment.len < 1 || segment.len > OUTCALL_PATH_SEGMENT_MAX) return false;
    if (hblob_path_dots_bad(segment)) return false;
    for (size_t index = 0; index < segment.len; index++) {
        if (!hblob_segment_byte_ok((unsigned char)segment.ptr[index])) return false;
    }
    return true;
}

static bool hblob_path_slot(const outcall_request_blobs *fixed, uint8_t *slot) {
    for (uint8_t index = 0; index < OUTCALL_BLOB_PARTS_MAX; index++) {
        if (fixed->blob_encoding[index] == OUTCALL_BLOB_ENC_PATH_SEGMENT) {
            *slot = index;
            return true;
        }
    }
    return false;
}

static https_blob_rc hblob_take_path_blob(https *driver, const outcall_request_blobs *fixed, uint8_t index,
                                          core_str_t *segment) {
    uint32_t actual = 0;
    const uint8_t *hash = fixed->blob_hash + (size_t)index * OUTCALL_HASH_BYTES;
    const unsigned char *window = blobs_window(driver->config.blobs, hash, &actual);
    if (window == NULL) return HTTPS_BLOB_MISSING;
    if (actual != fixed->blob_bytes[index]) return HTTPS_BLOB_LENGTH;
    *segment = (core_str_t){.ptr = (const char *)window, .len = actual};
    if (!hblob_path_segment_ok(*segment)) {
        return actual > OUTCALL_PATH_SEGMENT_MAX ? HTTPS_BLOB_TOO_LONG : HTTPS_BLOB_MALFORMED;
    }
    return HTTPS_BLOB_OK;
}

typedef struct hblob_path_job {
    https_fill_job *job;
    const https_request *request;
    const outcall_request_blobs *fixed;
    core_str_t segment;
    size_t prefix_len;
    size_t suffix_len;
    uint8_t slot;
} hblob_path_job;

static cred_rc hblob_path_prefix(hblob_path_job *state) {
    https_fill_job *job = state->job;
    core_str_t template_bytes = hblob_slice(state->request->path, 0, state->fixed->blob_place[state->slot]);
    job->most = CRED_PATH_MAX;
    cred_rc verdict = https_fill_one(job, template_bytes, HTTPS_OUT_PATH);
    if (verdict != CRED_OK) return verdict;
    core_str_t value = job->filled->outputs[HTTPS_OUT_PATH];
    if (value.len > CRED_PATH_MAX) return CRED_TOO_LONG;
    if (value.len > 0) memcpy(job->driver->answer, value.ptr, value.len);
    state->prefix_len = value.len;
    return CRED_OK;
}

static cred_rc hblob_path_suffix(hblob_path_job *state) {
    https_fill_job *job = state->job;
    uint32_t place = state->fixed->blob_place[state->slot];
    core_str_t template_bytes = hblob_slice(state->request->path, place, state->fixed->path_bytes);
    job->most = CRED_PATH_MAX;
    cred_rc verdict = https_fill_one(job, template_bytes, HTTPS_OUT_PATH);
    if (verdict != CRED_OK) {
        https_wipe(job->driver->answer, state->prefix_len);
        return verdict;
    }
    state->suffix_len = job->filled->outputs[HTTPS_OUT_PATH].len;
    if (state->prefix_len + state->segment.len + state->suffix_len > CRED_PATH_MAX) {
        https_wipe(job->driver->answer, state->prefix_len);
        return CRED_TOO_LONG;
    }
    return CRED_OK;
}

static void hblob_path_put(hblob_path_job *state) {
    https *driver = state->job->driver;
    size_t total = state->prefix_len + state->segment.len + state->suffix_len;
    size_t suffix_at = state->prefix_len + state->segment.len;
    if (state->suffix_len > 0) memmove(driver->work + suffix_at, driver->work, state->suffix_len);
    if (state->prefix_len > 0) memcpy(driver->work, driver->answer, state->prefix_len);
    memcpy(driver->work + state->prefix_len, state->segment.ptr, state->segment.len);
    state->job->filled->outputs[HTTPS_OUT_PATH] = (core_str_t){(const char *)driver->work, total};
    https_wipe(driver->answer, state->prefix_len);
}

static cred_rc hblob_fill_path(https_fill_job *job, const https_request *request, const outcall_request_blobs *fixed,
                               uint8_t slot) {
    hblob_path_job state = {.job = job, .request = request, .fixed = fixed, .slot = slot};
    https_blob_rc blob_rc = hblob_take_path_blob(job->driver, fixed, slot, &state.segment);
    if (blob_rc != HTTPS_BLOB_OK) {
        job->filled->blob_rc = blob_rc;
        return CRED_OK;
    }
    cred_rc verdict = hblob_path_prefix(&state);
    if (verdict != CRED_OK) return verdict;
    verdict = hblob_path_suffix(&state);
    if (verdict != CRED_OK) return verdict;
    hblob_path_put(&state);
    return CRED_OK;
}

cred_rc https_fill_path_blobs(https_fill_job *job, const https_request *request, core_str_t template_bytes) {
    outcall_request_blobs fixed;
    uint8_t slot = 0;
    if (request->raw == NULL) {
        job->filled->blob_rc = HTTPS_BLOB_MALFORMED;
        return CRED_OK;
    }
    memcpy(&fixed, request->raw, sizeof fixed);
    if (!hblob_path_slot(&fixed, &slot)) return https_fill_one(job, template_bytes, HTTPS_OUT_PATH);
    if (!https_blobs_valid(&fixed)) {
        job->filled->blob_rc = HTTPS_BLOB_MALFORMED;
        return CRED_OK;
    }
    return hblob_fill_path(job, request, &fixed, slot);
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
