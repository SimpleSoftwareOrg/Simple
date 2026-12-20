#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/https/tests/fixture.h"
#include "lib/fmt/jutf8/jutf8.h"

enum { HRBF_BLOBS_MAX = 4, HRBF_BLOB_LEN_MAX = 64, HRBF_EXPECTED_MAX = 16384 };

typedef struct hrbf_input {
    const uint8_t *data;
    size_t size;
    size_t pos;
} hrbf_input;

typedef struct hrbf_plan {
    outcall_request_blobs fixed;
    unsigned char raw[HRBF_BLOBS_MAX * HRBF_BLOB_LEN_MAX];
    uint32_t raw_len[HRBF_BLOBS_MAX];
    size_t span_start[HRBF_BLOBS_MAX];
    size_t span_len[HRBF_BLOBS_MAX];
    bool expect_ok;
    bool prepared;
    uint64_t next_stream;
    uint64_t next_seq;
} hrbf_plan;

static hrbf_plan hrbf_state;
static fx_template hrbf_path;
static fx_template hrbf_body;
static unsigned char hrbf_req_buf[HTTPS_REQUEST_MAX];
static unsigned char hrbf_expected[HRBF_EXPECTED_MAX];
static size_t hrbf_expected_len;
static const char hrbf_secret_value[] = "fuzz-secret-value-987654321";

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void hrbf_require(bool holds) {
    if (!holds) abort();
}

static uint8_t hrbf_byte(hrbf_input *input) {
    if (input->pos >= input->size) return 0;
    return input->data[input->pos++];
}

static void hrbf_prepare(void) {
    https_config config;
    hrbf_require(fx_start_with("ALPHA_TOKEN=fuzz-secret-value-987654321\nALPHA_TOKEN_HOSTS=alpha.example\n"));
    https_fx_kinds[0].blob_request_kind = FIRST_BLOB_REQUEST;
    https_fx_kinds[0].blob_answered_kind = FIRST_BLOB_ANSWERED;
    config = https_fx_config();
    hrbf_require(https_init(&fx_driver, &config));
    https_fx_save();
    hrbf_state.next_stream = 1000;
    hrbf_state.next_seq = 1;
    hrbf_state.prepared = true;
}

static int hrbf_b64_val(unsigned char symbol) {
    if (symbol >= 'A' && symbol <= 'Z') return (int)(symbol - 'A');
    if (symbol >= 'a' && symbol <= 'z') return (int)(symbol - 'a' + 26);
    if (symbol >= '0' && symbol <= '9') return (int)(symbol - '0' + 52);
    if (symbol == '+') return 62;
    return symbol == '/' ? 63 : -1;
}

static bool hrbf_b64_emit(const int *vals, unsigned char *dst, size_t *out_pos) {
    dst[(*out_pos)++] = (unsigned char)((unsigned)vals[0] << 2 | (unsigned)vals[1] >> 4);
    if (vals[2] >= 0) dst[(*out_pos)++] = (unsigned char)(((unsigned)vals[1] & 15u) << 4 | (unsigned)vals[2] >> 2);
    if (vals[3] >= 0) dst[(*out_pos)++] = (unsigned char)(((unsigned)vals[2] & 3u) << 6 | (unsigned)vals[3]);
    return true;
}

static bool hrbf_b64_vals_ok(const int *vals, bool last) {
    bool has_pad = vals[2] == -2 || vals[3] == -2;
    if (vals[0] < 0 || vals[1] < 0 || vals[2] == -1 || vals[3] == -1) return false;
    if (vals[2] == -2 && vals[3] != -2) return false;
    return !has_pad || last;
}

static bool hrbf_b64_quad(const unsigned char *quad, bool last, unsigned char *dst, size_t *out_pos) {
    int vals[4];
    vals[0] = hrbf_b64_val(quad[0]);
    vals[1] = hrbf_b64_val(quad[1]);
    vals[2] = quad[2] == '=' ? -2 : hrbf_b64_val(quad[2]);
    vals[3] = quad[3] == '=' ? -2 : hrbf_b64_val(quad[3]);
    if (!hrbf_b64_vals_ok(vals, last)) return false;
    return hrbf_b64_emit(vals, dst, out_pos);
}

static bool hrbf_check_b64(const unsigned char *enc, size_t enc_len, const unsigned char *raw, size_t raw_len) {
    unsigned char decoded[HRBF_BLOB_LEN_MAX + 4];
    size_t out_pos = 0;
    if (enc_len % 4u != 0 || (enc_len / 4u) * 3u > sizeof decoded) return false;
    for (size_t pos = 0; pos < enc_len; pos += 4u) {
        if (!hrbf_b64_quad(enc + pos, pos + 4u == enc_len, decoded, &out_pos)) return false;
    }
    return out_pos == raw_len && (raw_len == 0 || memcmp(decoded, raw, raw_len) == 0);
}

static int hrbf_hex_val(unsigned char symbol, bool upper_only) {
    if (symbol >= '0' && symbol <= '9') return (int)(symbol - '0');
    if (symbol >= 'A' && symbol <= 'F') return (int)(symbol - 'A' + 10);
    if (!upper_only && symbol >= 'a' && symbol <= 'f') return (int)(symbol - 'a' + 10);
    return -1;
}

static bool hrbf_unreserved(unsigned char symbol) {
    if ((symbol >= 'A' && symbol <= 'Z') || (symbol >= 'a' && symbol <= 'z')) return true;
    if (symbol >= '0' && symbol <= '9') return true;
    return symbol == '-' || symbol == '.' || symbol == '_' || symbol == '~';
}

static size_t hrbf_url_step(const unsigned char *enc, size_t left, unsigned char *decoded) {
    int high;
    int low;
    if (hrbf_unreserved(enc[0])) {
        *decoded = enc[0];
        return 1;
    }
    if (enc[0] != '%' || left < 3u) return 0;
    high = hrbf_hex_val(enc[1], true);
    low = hrbf_hex_val(enc[2], true);
    if (high < 0 || low < 0) return 0;
    *decoded = (unsigned char)((unsigned)high << 4 | (unsigned)low);
    return 3;
}

static bool hrbf_check_url(const unsigned char *enc, size_t enc_len, const unsigned char *raw, size_t raw_len) {
    size_t pos = 0;
    size_t out_pos = 0;
    while (pos < enc_len && out_pos < raw_len) {
        unsigned char decoded = 0;
        size_t used = hrbf_url_step(enc + pos, enc_len - pos, &decoded);
        if (used == 0 || decoded != raw[out_pos++]) return false;
        pos += used;
    }
    return pos == enc_len && out_pos == raw_len;
}

static bool hrbf_json_ctrl(const unsigned char *enc, size_t left, unsigned char *decoded) {
    int high;
    int low;
    if (left < 6u || enc[1] != 'u' || enc[2] != '0' || enc[3] != '0') return false;
    high = hrbf_hex_val(enc[4], false);
    low = hrbf_hex_val(enc[5], false);
    if (high < 0 || low < 0 || high > 1) return false;
    *decoded = (unsigned char)((unsigned)high << 4 | (unsigned)low);
    return true;
}

static bool hrbf_check_json_esc(const unsigned char *enc, size_t left, unsigned char *decoded, size_t *used) {
    if (left < 2u) return false;
    if (enc[1] == '"' || enc[1] == '\\') {
        *decoded = enc[1];
        *used = 2;
        return true;
    }
    *used = 6;
    return hrbf_json_ctrl(enc, left, decoded);
}

static bool hrbf_json_raw_step(const unsigned char *enc, size_t left, const unsigned char *raw, size_t *step_out) {
    size_t seq = json_utf8_seq_len(enc, left);
    if (seq == 0 || enc[0] < 0x20 || enc[0] == '"' || seq > *step_out) return false;
    if (memcmp(enc, raw, seq) != 0) return false;
    *step_out = seq;
    return true;
}

static bool hrbf_check_json(const unsigned char *enc, size_t enc_len, const unsigned char *raw, size_t raw_len) {
    size_t pos = 0;
    size_t out_pos = 0;
    while (pos < enc_len && out_pos < raw_len) {
        size_t used = raw_len - out_pos;
        if (enc[pos] == '\\') {
            unsigned char decoded = 0;
            if (!hrbf_check_json_esc(enc + pos, enc_len - pos, &decoded, &used) || raw[out_pos] != decoded) return false;
            pos += used;
            out_pos += 1;
            continue;
        }
        if (!hrbf_json_raw_step(enc + pos, enc_len - pos, raw + out_pos, &used)) return false;
        pos += used;
        out_pos += used;
    }
    return pos == enc_len && out_pos == raw_len;
}

static bool hrbf_valid_utf8(const unsigned char *raw, size_t raw_len) {
    size_t pos = 0;
    while (pos < raw_len) {
        size_t seq = json_utf8_seq_len(raw + pos, raw_len - pos);
        if (seq == 0) return false;
        pos += seq;
    }
    return true;
}

static unsigned char *hrbf_raw_at(uint8_t index) {
    return hrbf_state.raw + (size_t)index * HRBF_BLOB_LEN_MAX;
}

static void hrbf_fill_blob(hrbf_input *input, uint8_t index) {
    uint8_t mode = hrbf_byte(input);
    uint32_t len = hrbf_byte(input) % (HRBF_BLOB_LEN_MAX + 1u);
    unsigned char *slot = hrbf_raw_at(index);
    if ((mode & 3u) == 0 && len >= 20) {
        static fx_template hostile;
        core_str_t marker;
        fx_template_begin(&hostile);
        cred_put_name(&hostile.writer, CRED_SECRET, https_fx_text("ALPHA_TOKEN"));
        marker = fx_template_end(&hostile);
        memcpy(slot, marker.ptr, marker.len);
        memcpy(slot + marker.len, "\"\\\r\n", 4);
        hrbf_state.raw_len[index] = (uint32_t)marker.len + 4u;
        return;
    }
    for (uint32_t pos = 0; pos < len; pos++) slot[pos] = hrbf_byte(input);
    hrbf_state.raw_len[index] = len;
}

static void hrbf_build_one_blob(hrbf_input *input, uint8_t index, uint32_t place) {
    uint8_t enc = (uint8_t)(hrbf_byte(input) % 4u);
    uint8_t fault = hrbf_byte(input);
    uint8_t hash[OUTCALL_HASH_BYTES];
    blobs_put_request put;
    unsigned char *slot = hrbf_raw_at(index);
    hrbf_fill_blob(input, index);
    memset(hash, 0x77, sizeof hash);
    if ((fault & 7u) != 0) {
        put = (blobs_put_request){.system = DESK, .kind = FIRST_STORED, .source = IO_SOURCE_PARTS,
                                  .stream = hrbf_state.next_stream++, .bytes = slot,
                                  .len = hrbf_state.raw_len[index]};
        hrbf_require(blobs_put(&https_fx_store, &put, hash) && https_fx_run());
    } else hrbf_state.expect_ok = false;
    hrbf_state.fixed.blob_encoding[index] = enc;
    hrbf_state.fixed.blob_bytes[index] = (fault & 15u) == 8u ? hrbf_state.raw_len[index] + 1u : hrbf_state.raw_len[index];
    hrbf_state.fixed.blob_place[index] = place;
    memcpy(hrbf_state.fixed.blob_hash + (size_t)index * OUTCALL_HASH_BYTES, hash, OUTCALL_HASH_BYTES);
    if (enc == 0 || (fault & 15u) == 8u) hrbf_state.expect_ok = false;
    if (enc == 1 && !hrbf_valid_utf8(slot, hrbf_state.raw_len[index])) hrbf_state.expect_ok = false;
}

static void hrbf_append_exp(const char *ptr, size_t len) {
    hrbf_require(len <= sizeof hrbf_expected - hrbf_expected_len);
    if (len > 0) memcpy(hrbf_expected + hrbf_expected_len, ptr, len);
    hrbf_expected_len += len;
}

static void hrbf_add_chunk(hrbf_input *input) {
    uint8_t choice = (uint8_t)(hrbf_byte(input) % 3u);
    if (choice == 1u) {
        cred_put_literal(&hrbf_body.writer, https_fx_text("{\"k\":\""));
        hrbf_append_exp("{\"k\":\"", 6);
    } else if (choice == 2u) {
        cred_put_name(&hrbf_body.writer, CRED_SECRET, https_fx_text("ALPHA_TOKEN"));
        hrbf_append_exp(hrbf_secret_value, strlen(hrbf_secret_value));
    }
}

static size_t hrbf_encode_req(core_str_t path, core_str_t body) {
    size_t offset = OUTCALL_REQUEST_BLOBS_BYTES;
    hrbf_state.fixed.starts = https_fx_starts();
    hrbf_state.fixed.go_seq = hrbf_state.next_seq++;
    hrbf_state.fixed.method_bytes = 4;
    hrbf_state.fixed.host_bytes = 13;
    hrbf_state.fixed.path_bytes = (uint16_t)path.len;
    hrbf_state.fixed.body_bytes = (uint32_t)body.len;
    memcpy(hrbf_req_buf, &hrbf_state.fixed, sizeof hrbf_state.fixed);
    memcpy(hrbf_req_buf + offset, "POST", 4);
    offset += 4;
    memcpy(hrbf_req_buf + offset, "alpha.example", 13);
    offset += 13;
    memcpy(hrbf_req_buf + offset, path.ptr, path.len);
    offset += path.len;
    if (body.len > 0) memcpy(hrbf_req_buf + offset, body.ptr, body.len);
    return offset + body.len;
}

static void hrbf_check_span(uint8_t index) {
    size_t start = hrbf_state.span_start[index];
    size_t len = hrbf_state.span_len[index];
    const unsigned char *enc = (const unsigned char *)fx_wire.body.ptr + start;
    const unsigned char *raw = hrbf_raw_at(index);
    uint32_t raw_len = hrbf_state.raw_len[index];
    uint8_t kind = hrbf_state.fixed.blob_encoding[index];
    if (kind == 1) hrbf_require(hrbf_check_json(enc, len, raw, raw_len));
    else if (kind == 2) hrbf_require(hrbf_check_b64(enc, len, raw, raw_len));
    else hrbf_require(hrbf_check_url(enc, len, raw, raw_len));
    if (!fx_holds_run(raw, raw_len, https_fx_text(hrbf_secret_value))) {
        hrbf_require(!fx_holds_run(enc, len, https_fx_text(hrbf_secret_value)));
    }
}

static size_t hrbf_ref_encoded_len(uint8_t index) {
    const unsigned char *raw = hrbf_raw_at(index);
    size_t len = hrbf_state.raw_len[index];
    uint8_t enc = hrbf_state.fixed.blob_encoding[index];
    size_t total = 0;
    if (enc == 2) return ((len + 2u) / 3u) * 4u;
    for (size_t pos = 0; pos < len; pos++) {
        if (enc == 1) total += (raw[pos] == '"' || raw[pos] == '\\') ? 2u : (raw[pos] < 0x20 ? 6u : 1u);
        else total += hrbf_unreserved(raw[pos]) ? 1u : 3u;
    }
    return total;
}

static void hrbf_record_spans(void) {
    size_t used = 0;
    for (uint8_t index = 0; index < hrbf_state.fixed.blob_count; index++) {
        size_t chunk_len = hrbf_state.span_start[index];
        hrbf_state.span_start[index] = used + chunk_len;
        hrbf_state.span_len[index] = hrbf_ref_encoded_len(index);
        used = hrbf_state.span_start[index] + hrbf_state.span_len[index];
    }
}

static void hrbf_check_chunks(void) {
    size_t exp_pos = 0;
    size_t wire_pos = 0;
    for (uint8_t index = 0; index < hrbf_state.fixed.blob_count; index++) {
        size_t chunk_len = hrbf_state.span_start[index] - wire_pos;
        if (chunk_len > 0) hrbf_require(memcmp(fx_wire.body.ptr + wire_pos, hrbf_expected + exp_pos, chunk_len) == 0);
        exp_pos += chunk_len;
        wire_pos = hrbf_state.span_start[index] + hrbf_state.span_len[index];
    }
    hrbf_require(hrbf_expected_len - exp_pos == fx_wire.body.len - wire_pos);
    if (exp_pos < hrbf_expected_len) {
        hrbf_require(memcmp(fx_wire.body.ptr + wire_pos, hrbf_expected + exp_pos, hrbf_expected_len - exp_pos) == 0);
    }
}

static bool hrbf_answer_zero(void) {
    for (size_t index = 0; index < HTTPS_INLINE_MAX; index++) {
        if (fx_driver.answer[index] != 0) return false;
    }
    return true;
}

static void hrbf_verify_sent(void) {
    if (!hrbf_state.expect_ok) {
        hrbf_require(fx_wire.exchanges == 0 && fx_answer_is(FIRST, HTTPS_BAD_BLOB, 0));
        hrbf_require(fx_books[FIRST].last.len == OUTCALL_ANSWERED_BLOBS_BYTES);
        return;
    }
    hrbf_require(fx_wire.exchanges == 1 && fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    hrbf_require(fx_wire.body.len <= HTTPS_BLOB_BODY_MAX);
    hrbf_check_chunks();
    for (uint8_t index = 0; index < hrbf_state.fixed.blob_count; index++) hrbf_check_span(index);
    hrbf_require(!fx_holds_run(fx_books[FIRST].last.bytes, fx_books[FIRST].last.len, https_fx_text(hrbf_secret_value)));
}

static size_t hrbf_build_case(hrbf_input *input) {
    uint8_t count = (uint8_t)(hrbf_byte(input) % (HRBF_BLOBS_MAX + 1u));
    size_t prev_exp = 0;
    core_str_t path;
    core_str_t body;
    memset(&hrbf_state.fixed, 0, sizeof hrbf_state.fixed);
    hrbf_state.fixed.blob_count = count;
    hrbf_state.expect_ok = true;
    hrbf_expected_len = 0;
    fx_template_begin(&hrbf_path);
    cred_put_literal(&hrbf_path.writer, https_fx_text("/fuzz"));
    path = fx_template_end(&hrbf_path);
    fx_template_begin(&hrbf_body);
    for (uint8_t index = 0; index < count; index++) {
        hrbf_add_chunk(input);
        hrbf_state.span_start[index] = hrbf_expected_len - prev_exp;
        prev_exp = hrbf_expected_len;
        hrbf_build_one_blob(input, index, (uint32_t)core_buf_len(&hrbf_body.buf));
    }
    hrbf_add_chunk(input);
    body = fx_template_end(&hrbf_body);
    hrbf_record_spans();
    return hrbf_encode_req(path, body);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    hrbf_input input = {.data = data, .size = size, .pos = 0};
    size_t req_len;
    if (!hrbf_state.prepared) hrbf_prepare();
    https_fx_restore();
    memset(&fx_wire, 0, sizeof fx_wire);
    req_len = hrbf_build_case(&input);
    fx_next = fx_ok(200, "ok");
    hrbf_require(fx_take_bytes(FIRST_BLOB_REQUEST, hrbf_req_buf, (uint32_t)req_len, false));
    https_fx_turn();
    hrbf_require(https_fx_run());
    hrbf_verify_sent();
    hrbf_require(fx_work_zero() && fx_index_zero() && hrbf_answer_zero());
    return 0;
}
