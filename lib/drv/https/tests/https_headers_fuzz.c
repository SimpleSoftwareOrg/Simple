#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/drv/https/tests/fixture.h"
#include "lib/io/httpsx/httpsx.h"

enum {
    HTTPS_HEADERS_FUZZ_NAME_ROOM = 64,
    HTTPS_HEADERS_FUZZ_VALUE_ROOM = 256,
    HTTPS_HEADERS_FUZZ_HEAD_ROOM = 2048
};

typedef struct https_headers_fuzz_input {
    const uint8_t *data;
    size_t size;
    size_t pos;
} https_headers_fuzz_input;

typedef struct https_headers_fuzz_case {
    outcall_request_headers fixed;
    unsigned char names[OUTCALL_HEADER_COUNT_MAX][HTTPS_HEADERS_FUZZ_NAME_ROOM];
    unsigned char values[OUTCALL_HEADER_COUNT_MAX][HTTPS_HEADERS_FUZZ_VALUE_ROOM];
    unsigned char expected_values[OUTCALL_HEADER_COUNT_MAX][HTTPS_HEADERS_FUZZ_VALUE_ROOM];
    unsigned char secret[HTTPS_HEADERS_FUZZ_VALUE_ROOM];
    size_t name_lens[OUTCALL_HEADER_COUNT_MAX];
    size_t value_lens[OUTCALL_HEADER_COUNT_MAX];
    size_t expected_lens[OUTCALL_HEADER_COUNT_MAX];
    size_t secret_len;
    unsigned char payload[HTTPS_REQUEST_MAX];
    size_t payload_len;
    bool expected_ok;
} https_headers_fuzz_case;

static https_headers_fuzz_case https_headers_fuzz_state;
static unsigned char https_headers_fuzz_head_storage[HTTPS_HEADERS_FUZZ_HEAD_ROOM];
static char https_headers_fuzz_line_storage[HTTPS_HEADERS_FUZZ_VALUE_ROOM + OUTCALL_HEADER_NAME_MAX + 8];
static bool https_headers_fuzz_prepared;
static fx_template https_headers_fuzz_path_template;
static core_str_t https_headers_fuzz_path;

static const char *const HTTPS_HEADERS_FUZZ_DENY[14] = {
    "host", "content-length", "transfer-encoding", "connection", "authorization", "cookie",
    "proxy-authorization", "upgrade", "te", "trailer", "expect", "content-type", "accept", "user-agent"
};

static void https_headers_fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint8_t https_headers_fuzz_byte(https_headers_fuzz_input *input) {
    if (input->pos >= input->size) return 0;
    return input->data[input->pos++];
}

static size_t https_headers_fuzz_pick(uint8_t selector, const uint16_t *choices, size_t count) {
    return choices[selector % count];
}

static unsigned char https_headers_fuzz_visible(uint8_t raw) {
    return (unsigned char)(0x20u + (raw % 0x5Fu));
}

static unsigned char https_headers_fuzz_name_byte(uint8_t raw) {
    static const char allowed[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-";
    if ((raw & 7u) == 0u) return raw;
    return (unsigned char)allowed[raw % (sizeof allowed - 1u)];
}

static unsigned char https_headers_fuzz_value_byte(uint8_t raw) {
    if ((raw & 15u) == 0u) return raw;
    return https_headers_fuzz_visible(raw);
}

static void https_headers_fuzz_set_name_len(outcall_request_headers *fixed, size_t index, uint8_t length) {
    if (index == 0) fixed->header_name_bytes_1 = length;
    if (index == 1) fixed->header_name_bytes_2 = length;
    if (index == 2) fixed->header_name_bytes_3 = length;
    if (index == 3) fixed->header_name_bytes_4 = length;
}

static void https_headers_fuzz_set_value_len(outcall_request_headers *fixed, size_t index, uint16_t length) {
    if (index == 0) fixed->header_value_bytes_1 = length;
    if (index == 1) fixed->header_value_bytes_2 = length;
    if (index == 2) fixed->header_value_bytes_3 = length;
    if (index == 3) fixed->header_value_bytes_4 = length;
}

static void https_headers_fuzz_secret(https_headers_fuzz_input *input) {
    static const uint16_t lengths[] = {1, 8, 16, 64, 127, 128, 129, 150};
    https_headers_fuzz_state.secret_len = https_headers_fuzz_pick(https_headers_fuzz_byte(input), lengths,
                                                                 sizeof lengths / sizeof lengths[0]);
    for (size_t index = 0; index < https_headers_fuzz_state.secret_len; index++) {
        uint8_t raw = https_headers_fuzz_byte(input);
        https_headers_fuzz_state.secret[index] = (raw & 7u) == 0u ? raw : https_headers_fuzz_visible(raw);
    }
}

static size_t https_headers_fuzz_template(unsigned char *into) {
    static const core_str_t name = {"fuzz_token", 10u};
    core_buf_t buffer;
    cred_writer writer;
    https_headers_fuzz_require(core_buf_init(&buffer, (char *)into, HTTPS_HEADERS_FUZZ_VALUE_ROOM));
    memset(&writer, 0, sizeof writer);
    writer.out = &buffer;
    cred_put_name(&writer, CRED_TAKEN, name);
    https_headers_fuzz_require(!core_buf_overflow(&buffer) && writer.depth == 0);
    return core_buf_len(&buffer);
}

static void https_headers_fuzz_one_header(https_headers_fuzz_input *input, size_t index) {
    static const uint16_t name_lengths[] = {0, 1, 4, 10, 20, 39, 40, 41, 44};
    static const uint16_t value_lengths[] = {0, 1, 10, 63, 127, 128, 129, 140, 200};
    outcall_request_headers *fixed = &https_headers_fuzz_state.fixed;
    uint8_t secret_flag = (uint8_t)(https_headers_fuzz_byte(input) & 1u);
    size_t name_len = https_headers_fuzz_pick(https_headers_fuzz_byte(input), name_lengths,
                                               sizeof name_lengths / sizeof name_lengths[0]);
    https_headers_fuzz_state.name_lens[index] = name_len;
    fixed->header_secret[index] = secret_flag;
    https_headers_fuzz_set_name_len(fixed, index, (uint8_t)name_len);
    for (size_t offset = 0; offset < name_len; offset++) {
        https_headers_fuzz_state.names[index][offset] = https_headers_fuzz_name_byte(https_headers_fuzz_byte(input));
    }
    if (secret_flag != 0) {
        https_headers_fuzz_state.value_lens[index] = https_headers_fuzz_template(https_headers_fuzz_state.values[index]);
    } else {
        size_t value_len = https_headers_fuzz_pick(https_headers_fuzz_byte(input), value_lengths,
                                                   sizeof value_lengths / sizeof value_lengths[0]);
        https_headers_fuzz_state.value_lens[index] = value_len;
        for (size_t offset = 0; offset < value_len; offset++) {
            https_headers_fuzz_state.values[index][offset] = https_headers_fuzz_value_byte(https_headers_fuzz_byte(input));
        }
    }
    https_headers_fuzz_set_value_len(fixed, index, (uint16_t)https_headers_fuzz_state.value_lens[index]);
}

static void https_headers_fuzz_generate(https_headers_fuzz_input *input) {
    memset(&https_headers_fuzz_state, 0, sizeof https_headers_fuzz_state);
    https_headers_fuzz_state.fixed.header_count = (uint8_t)(https_headers_fuzz_byte(input) % 5u);
    https_headers_fuzz_secret(input);
    for (size_t index = 0; index < https_headers_fuzz_state.fixed.header_count; index++) {
        https_headers_fuzz_one_header(input, index);
    }
}

static unsigned char https_headers_fuzz_lower(unsigned char byte) {
    return byte >= 'A' && byte <= 'Z' ? (unsigned char)(byte + ('a' - 'A')) : byte;
}

static bool https_headers_fuzz_name_byte_ok(unsigned char byte) {
    if ((byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z')) return true;
    return (byte >= '0' && byte <= '9') || byte == '-';
}

static bool https_headers_fuzz_name_ok(const unsigned char *name, size_t len) {
    if (len < 1u || len > OUTCALL_HEADER_NAME_MAX) return false;
    for (size_t index = 0; index < len; index++) {
        if (!https_headers_fuzz_name_byte_ok(name[index])) return false;
    }
    return true;
}

static bool https_headers_fuzz_equals_lower(const unsigned char *name, size_t len, const char *lower) {
    size_t lower_len = strlen(lower);
    if (len != lower_len) return false;
    for (size_t index = 0; index < len; index++) {
        if (https_headers_fuzz_lower(name[index]) != (unsigned char)lower[index]) return false;
    }
    return true;
}

static bool https_headers_fuzz_denied(const unsigned char *name, size_t len) {
    for (size_t index = 0; index < sizeof HTTPS_HEADERS_FUZZ_DENY / sizeof HTTPS_HEADERS_FUZZ_DENY[0]; index++) {
        if (https_headers_fuzz_equals_lower(name, len, HTTPS_HEADERS_FUZZ_DENY[index])) return true;
    }
    return false;
}

static bool https_headers_fuzz_same_name(const unsigned char *left, size_t left_len,
                                         const unsigned char *right, size_t right_len) {
    if (left_len != right_len) return false;
    for (size_t index = 0; index < left_len; index++) {
        if (https_headers_fuzz_lower(left[index]) != https_headers_fuzz_lower(right[index])) return false;
    }
    return true;
}

static bool https_headers_fuzz_bytes_ok(const unsigned char *bytes, size_t len) {
    if (len > OUTCALL_HEADER_VALUE_MAX) return false;
    for (size_t index = 0; index < len; index++) {
        if (bytes[index] < 0x20u || bytes[index] > 0x7Eu) return false;
    }
    return true;
}

static bool https_headers_fuzz_expected(void) {
    https_headers_fuzz_case *state = &https_headers_fuzz_state;
    for (size_t index = 0; index < state->fixed.header_count; index++) {
        if (!https_headers_fuzz_name_ok(state->names[index], state->name_lens[index])) return false;
        if (https_headers_fuzz_denied(state->names[index], state->name_lens[index])) return false;
        for (size_t earlier = 0; earlier < index; earlier++) {
            if (https_headers_fuzz_same_name(state->names[index], state->name_lens[index],
                                             state->names[earlier], state->name_lens[earlier])) return false;
        }
        if (state->fixed.header_secret[index] == OUTCALL_HEADER_LITERAL) {
            memcpy(state->expected_values[index], state->values[index], state->value_lens[index]);
            state->expected_lens[index] = state->value_lens[index];
            if (!https_headers_fuzz_bytes_ok(state->expected_values[index], state->expected_lens[index])) return false;
        } else {
            memcpy(state->expected_values[index], state->secret, state->secret_len);
            state->expected_lens[index] = state->secret_len;
            if (!https_headers_fuzz_bytes_ok(state->expected_values[index], state->expected_lens[index])) return false;
        }
    }
    return true;
}

static size_t https_headers_fuzz_append(size_t offset, const unsigned char *bytes, size_t len) {
    if (len > 0) memcpy(https_headers_fuzz_state.payload + offset, bytes, len);
    return offset + len;
}

static void https_headers_fuzz_encode(void) {
    https_headers_fuzz_case *state = &https_headers_fuzz_state;
    size_t offset = OUTCALL_REQUEST_HEADERS_BYTES;
    state->fixed.method_bytes = 3;
    state->fixed.host_bytes = 13;
    state->fixed.path_bytes = (uint16_t)https_headers_fuzz_path.len;
    memcpy(state->payload, &state->fixed, sizeof state->fixed);
    offset = https_headers_fuzz_append(offset, (const unsigned char *)"GET", 3);
    offset = https_headers_fuzz_append(offset, (const unsigned char *)"alpha.example", 13);
    offset = https_headers_fuzz_append(offset, (const unsigned char *)https_headers_fuzz_path.ptr,
                                       https_headers_fuzz_path.len);
    for (size_t index = 0; index < OUTCALL_HEADER_COUNT_MAX; index++) {
        offset = https_headers_fuzz_append(offset, state->names[index], state->name_lens[index]);
    }
    for (size_t index = 0; index < OUTCALL_HEADER_COUNT_MAX; index++) {
        offset = https_headers_fuzz_append(offset, state->values[index], state->value_lens[index]);
    }
    state->payload_len = offset;
}

static void https_headers_fuzz_prepare(void) {
    https_config config;
    https_headers_fuzz_require(fx_start_with("ALPHA_TOKEN=fuzz-secret-value-987654321\nALPHA_TOKEN_HOSTS=alpha.example\n"));
    https_fx_kinds[0].header_request_kind = FIRST_HEADER_REQUEST;
    https_fx_kinds[0].header_answered_kind = FIRST_HEADER_ANSWERED;
    config = https_fx_config();
    https_headers_fuzz_require(https_init(&fx_driver, &config));
    https_headers_fuzz_path = fx_literal(&https_headers_fuzz_path_template, "/fuzz");
    https_fx_save();
    https_headers_fuzz_prepared = true;
}

static bool https_headers_fuzz_next_line(core_str_t head, size_t *offset, core_str_t *line) {
    size_t start = *offset;
    while (*offset + 1u < head.len && !(head.ptr[*offset] == '\r' && head.ptr[*offset + 1u] == '\n')) (*offset)++;
    if (*offset + 1u >= head.len) return false;
    *line = (core_str_t){.ptr = head.ptr + start, .len = *offset - start};
    *offset += 2u;
    return true;
}

static void https_headers_fuzz_expect_line(core_str_t head, size_t *offset, core_str_t want) {
    core_str_t line;
    https_headers_fuzz_require(https_headers_fuzz_next_line(head, offset, &line));
    https_headers_fuzz_require(core_str_eq(line, want));
}

static void https_headers_fuzz_build_head(const https_wire *wire, core_buf_t *built) {
    httpsx_request_t request;
    httpsx_extra_t extra;
    memset(&request, 0, sizeof request);
    memset(&extra, 0, sizeof extra);
    request.method = wire->method;
    request.host = wire->host;
    request.path = wire->path;
    request.content_type = wire->content_type;
    request.authorization = wire->authorization;
    request.body = wire->body;
    extra.count = wire->header_count;
    for (size_t index = 0; index < wire->header_count; index++) {
        extra.headers[index].name = wire->header_names[index];
        extra.headers[index].value = wire->header_values[index];
    }
    https_headers_fuzz_require(core_buf_init(built, (char *)https_headers_fuzz_head_storage, sizeof https_headers_fuzz_head_storage));
    https_headers_fuzz_require(httpsx_request_build(built, &request, &extra, core_str_from_cstr("fuzz/0.1")));
}

static void https_headers_fuzz_check_extra_lines(core_str_t head, size_t *offset, const https_wire *wire) {
    for (size_t index = 0; index < wire->header_count; index++) {
        core_buf_t expected;
        core_str_t line;
        https_headers_fuzz_require(core_buf_init(&expected, https_headers_fuzz_line_storage, sizeof https_headers_fuzz_line_storage));
        core_buf_put_str(&expected, wire->header_names[index]);
        core_buf_put_char(&expected, ':');
        core_buf_put_char(&expected, ' ');
        core_buf_put_str(&expected, wire->header_values[index]);
        https_headers_fuzz_require(https_headers_fuzz_next_line(head, offset, &line));
        https_headers_fuzz_require(core_str_eq(line, core_buf_str(&expected)));
    }
}

static void https_headers_fuzz_check_head(const https_wire *wire) {
    core_buf_t built;
    core_str_t head;
    size_t offset = 0;
    https_headers_fuzz_build_head(wire, &built);
    head = core_buf_str(&built);
    https_headers_fuzz_expect_line(head, &offset, core_str_from_cstr("GET /fuzz HTTP/1.1"));
    https_headers_fuzz_expect_line(head, &offset, core_str_from_cstr("Host: alpha.example"));
    https_headers_fuzz_check_extra_lines(head, &offset, wire);
    https_headers_fuzz_expect_line(head, &offset, core_str_from_cstr("Accept: application/json"));
    https_headers_fuzz_expect_line(head, &offset, core_str_from_cstr("User-Agent: fuzz/0.1"));
    https_headers_fuzz_expect_line(head, &offset, core_str_from_cstr("Connection: close"));
    https_headers_fuzz_expect_line(head, &offset, core_str_from_cstr(""));
    https_headers_fuzz_require(offset == head.len);
}

static void https_headers_fuzz_verify_sent(void) {
    https_headers_fuzz_case *state = &https_headers_fuzz_state;
    static https_wire wire;
    memset(&wire, 0, sizeof wire);
    wire.method = fx_wire.method;
    wire.host = fx_wire.host;
    wire.path = fx_wire.path;
    wire.content_type = fx_wire.type;
    wire.authorization = fx_wire.authorization;
    wire.body = fx_wire.body;
    wire.header_count = fx_wire.header_count;
    for (size_t index = 0; index < fx_wire.header_count && index < HTTPS_HEADERS; index++) {
        wire.header_names[index] = fx_wire.header_names[index];
        wire.header_values[index] = fx_wire.header_values[index];
    }
    https_headers_fuzz_require(fx_wire.exchanges == 1);
    https_headers_fuzz_require(fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    https_headers_fuzz_require(fx_wire.header_count == state->fixed.header_count);
    for (size_t index = 0; index < state->fixed.header_count; index++) {
        core_str_t name = {.ptr = (const char *)state->names[index], .len = state->name_lens[index]};
        core_str_t value = {.ptr = (const char *)state->expected_values[index], .len = state->expected_lens[index]};
        https_headers_fuzz_require(core_str_eq(fx_wire.header_names[index], name));
        https_headers_fuzz_require(core_str_eq(fx_wire.header_values[index], value));
    }
    https_headers_fuzz_check_head(&wire);
    https_headers_fuzz_require(fx_work_zero() && fx_index_zero());
}

static void https_headers_fuzz_verify_refused(void) {
    https_headers_fuzz_require(fx_wire.exchanges == 0);
    https_headers_fuzz_require(fx_books[FIRST].answered == 1);
    https_headers_fuzz_require(https_fx_answer(FIRST)->exchanged == 0);
    https_headers_fuzz_require(fx_books[FIRST].last.len == OUTCALL_ANSWERED_HEADERS_BYTES);
    https_headers_fuzz_require(fx_work_zero() && fx_index_zero());
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    https_headers_fuzz_input input = {.data = data, .size = size, .pos = 0};
    if (!https_headers_fuzz_prepared) https_headers_fuzz_prepare();
    https_fx_restore();
    memset(&fx_wire, 0, sizeof fx_wire);
    https_headers_fuzz_generate(&input);
    https_headers_fuzz_require(secrets_take(&fx_secrets, core_str_from_cstr("fuzz_token"),
                                            core_str_from_cstr("alpha.example"),
                                            (core_str_t){(const char *)https_headers_fuzz_state.secret,
                                                         https_headers_fuzz_state.secret_len}) == SECRETS_OK);
    https_headers_fuzz_state.expected_ok = https_headers_fuzz_expected();
    https_headers_fuzz_encode();
    fx_next = fx_ok(200, "{}");
    https_headers_fuzz_require(fx_take_bytes(FIRST_HEADER_REQUEST, https_headers_fuzz_state.payload,
                                              (uint32_t)https_headers_fuzz_state.payload_len, false));
    https_fx_turn();
    https_headers_fuzz_require(https_fx_run());
    if (https_headers_fuzz_state.expected_ok) https_headers_fuzz_verify_sent();
    else https_headers_fuzz_verify_refused();
    return 0;
}
