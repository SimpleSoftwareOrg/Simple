#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/https/tests/fixture.h"

enum {
    HPF_STREAM_BASE = 2000,
    HPF_REQUEST_ROOM = HTTPS_REQUEST_MAX
};

typedef struct https_path_fuzz_input {
    const uint8_t *data;
    size_t size;
    size_t pos;
} https_path_fuzz_input;

static unsigned char https_path_fuzz_payload[HPF_REQUEST_ROOM];
static fx_template https_path_fuzz_path_template;
static bool https_path_fuzz_prepared;
static uint64_t https_path_fuzz_next_stream = HPF_STREAM_BASE;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void https_path_fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint8_t https_path_fuzz_byte(https_path_fuzz_input *input) {
    if (input->pos >= input->size) return 0;
    return input->data[input->pos++];
}

static bool https_path_fuzz_allowed(unsigned char byte) {
    if ((byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z')) return true;
    if (byte >= '0' && byte <= '9') return true;
    return byte == '-' || byte == '.' || byte == '_' || byte == '~';
}

static uint32_t https_path_fuzz_length(https_path_fuzz_input *input) {
    uint8_t pick = https_path_fuzz_byte(input);
    if (pick % 8u == 0u) return 0;
    if (pick % 8u == 1u) return 1;
    if (pick % 8u == 2u) return 2;
    if (pick % 8u == 3u) return 128;
    if (pick % 8u == 4u) return 129;
    return (uint32_t)(https_path_fuzz_byte(input) % 140u);
}

static uint32_t https_path_fuzz_fill(unsigned char *bytes, https_path_fuzz_input *input) {
    static const char allowed[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._~";
    uint32_t length = https_path_fuzz_length(input);
    uint8_t shape = https_path_fuzz_byte(input);
    for (uint32_t index = 0; index < length; index++) {
        uint8_t raw = https_path_fuzz_byte(input);
        bytes[index] = (raw & 3u) != 0u ? (unsigned char)allowed[raw % (sizeof allowed - 1u)] : raw;
    }
    if (shape % 16u == 5u && length >= 1) bytes[0] = '.';
    if (shape % 16u == 6u && length >= 2) {
        bytes[0] = '.';
        bytes[1] = '.';
    }
    return length;
}

static bool https_path_fuzz_segment_ok(const unsigned char *bytes, uint32_t length) {
    if (length < 1 || length > 128) return false;
    if (length == 1 && bytes[0] == '.') return false;
    if (length == 2 && bytes[0] == '.' && bytes[1] == '.') return false;
    for (uint32_t index = 0; index < length; index++) {
        if (!https_path_fuzz_allowed(bytes[index])) return false;
    }
    return true;
}

static void https_path_fuzz_prepare(void) {
    https_config config;
    https_path_fuzz_require(fx_start_with("ALPHA_TOKEN=alpha-token-with-some-words\nALPHA_TOKEN_HOSTS=alpha.example\n"));
    https_fx_kinds[0].blob_request_kind = FIRST_BLOB_REQUEST;
    https_fx_kinds[0].blob_answered_kind = FIRST_BLOB_ANSWERED;
    config = https_fx_config();
    https_path_fuzz_require(https_init(&fx_driver, &config));
    https_fx_save();
    https_path_fuzz_prepared = true;
}

static uint32_t https_path_fuzz_append(uint32_t offset, core_str_t part) {
    if (part.len > 0) memcpy(https_path_fuzz_payload + offset, part.ptr, part.len);
    return offset + (uint32_t)part.len;
}

static uint32_t https_path_fuzz_encode(const outcall_request_blobs *fixed, core_str_t path) {
    uint32_t offset = OUTCALL_REQUEST_BLOBS_BYTES;
    memcpy(https_path_fuzz_payload, fixed, sizeof *fixed);
    offset = https_path_fuzz_append(offset, https_fx_text("PUT"));
    offset = https_path_fuzz_append(offset, https_fx_text("alpha.example"));
    offset = https_path_fuzz_append(offset, path);
    offset = https_path_fuzz_append(offset, https_fx_text("application/json"));
    return offset;
}

static bool https_path_fuzz_store(const unsigned char *raw, uint32_t length, uint8_t *hash) {
    blobs_put_request put = {.system = DESK, .kind = FIRST_STORED, .source = IO_SOURCE_PARTS,
                             .stream = https_path_fuzz_next_stream++, .bytes = raw, .len = length};
    return blobs_put(&https_fx_store, &put, hash) && https_fx_run();
}

static core_str_t https_path_fuzz_build_path(uint32_t *place) {
    fx_template_begin(&https_path_fuzz_path_template);
    cred_put_literal(&https_path_fuzz_path_template.writer, https_fx_text("/v4/fuzz/"));
    *place = (uint32_t)core_buf_len(&https_path_fuzz_path_template.buf);
    cred_put_literal(&https_path_fuzz_path_template.writer, https_fx_text("/reply"));
    return fx_template_end(&https_path_fuzz_path_template);
}

static void https_path_fuzz_verify_ok(const unsigned char *raw, uint32_t length) {
    https_path_fuzz_require(fx_wire.exchanges == 1 && fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    https_path_fuzz_require(fx_wire.path.len == length + 15u);
    https_path_fuzz_require(memcmp(fx_wire.path.ptr, "/v4/fuzz/", 9) == 0);
    https_path_fuzz_require(memcmp(fx_wire.path.ptr + 9, raw, length) == 0);
    https_path_fuzz_require(memcmp(fx_wire.path.ptr + 9 + length, "/reply", 6) == 0);
    https_path_fuzz_require(fx_work_zero() && fx_index_zero());
}

static void https_path_fuzz_verify_refused(void) {
    https_path_fuzz_require(fx_wire.exchanges == 0 && fx_answer_is(FIRST, HTTPS_BAD_BLOB, 0));
    https_path_fuzz_require(fx_work_zero() && fx_index_zero());
}

static uint32_t https_path_fuzz_request(uint32_t length, const uint8_t *hash, uint32_t *place) {
    outcall_request_blobs fixed;
    core_str_t path;
    memset(&fixed, 0, sizeof fixed);
    path = https_path_fuzz_build_path(place);
    fixed.method_bytes = 3;
    fixed.host_bytes = 13;
    fixed.path_bytes = (uint16_t)path.len;
    fixed.type_bytes = 16;
    fixed.blob_count = 1;
    fixed.blob_encoding[0] = OUTCALL_BLOB_ENC_PATH_SEGMENT;
    fixed.blob_bytes[0] = length;
    fixed.blob_place[0] = *place;
    memcpy(fixed.blob_hash, hash, OUTCALL_HASH_BYTES);
    return https_path_fuzz_encode(&fixed, path);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static unsigned char raw[200];
    https_path_fuzz_input input = {.data = data, .size = size, .pos = 0};
    uint8_t hash[OUTCALL_HASH_BYTES];
    uint32_t length;
    uint32_t place = 0;
    uint32_t request_len;
    fx_script script = fx_ok(200, "{}");
    if (!https_path_fuzz_prepared) https_path_fuzz_prepare();
    https_fx_restore();
    memset(&fx_wire, 0, sizeof fx_wire);
    length = https_path_fuzz_fill(raw, &input);
    https_path_fuzz_require(https_path_fuzz_store(raw, length, hash));
    request_len = https_path_fuzz_request(length, hash, &place);
    fx_next = script;
    https_path_fuzz_require(fx_take_bytes(FIRST_BLOB_REQUEST, https_path_fuzz_payload, request_len, false));
    https_fx_turn();
    https_path_fuzz_require(https_fx_run());
    if (https_path_fuzz_segment_ok(raw, length)) https_path_fuzz_verify_ok(raw, length);
    else https_path_fuzz_verify_refused();
    return 0;
}
