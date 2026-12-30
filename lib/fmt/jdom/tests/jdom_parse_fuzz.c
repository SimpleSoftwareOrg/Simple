#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"

enum {
    JDOM_PARSE_FUZZ_INPUT_MAX = 8192,
    JDOM_PARSE_FUZZ_ARENA_BYTES = 1 << 21,
    JDOM_PARSE_FUZZ_STACK_MAX = JDOM_PARSE_FUZZ_INPUT_MAX + 1,
    JDOM_PARSE_FUZZ_SEED_COUNT = 5
};

static _Alignas(64) unsigned char g_jdom_parse_fuzz_arena_storage[JDOM_PARSE_FUZZ_ARENA_BYTES];
static const json_value_t *g_jdom_parse_fuzz_stack[JDOM_PARSE_FUZZ_STACK_MAX];
static size_t g_jdom_parse_fuzz_stack_count;
static const unsigned char *g_jdom_parse_fuzz_input_bytes;
static size_t g_jdom_parse_fuzz_input_length;
static const unsigned char *g_jdom_parse_fuzz_arena_bytes;
static size_t g_jdom_parse_fuzz_arena_length;
static bool g_jdom_parse_fuzz_seeded;

static const char *const g_jdom_parse_fuzz_seeds[JDOM_PARSE_FUZZ_SEED_COUNT] = {
    "{\"a\":[1,-0,18446744073709551615,-9223372036854775808,1.5e2],\"b\":\"x\\u00e9\"}",
    "[[],{}]",
    "\"\\ud83d\\ude00\"",
    "{\"\":\"\",\"k\":true}",
    "null"
};

static void jdom_parse_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool jdom_parse_fuzz_cont(unsigned char byte) {
    return byte >= 0x80u && byte <= 0xBFu;
}

static bool jdom_parse_fuzz_utf8_two(const unsigned char *bytes, size_t left, size_t *step) {
    if (left < 2u || !jdom_parse_fuzz_cont(bytes[1])) {
        return false;
    }
    *step = 2u;
    return true;
}

static bool jdom_parse_fuzz_utf8_three(const unsigned char *bytes, size_t left, size_t *step) {
    unsigned char second;
    if (left < 3u) {
        return false;
    }
    second = bytes[1];
    if (!jdom_parse_fuzz_cont(second) || !jdom_parse_fuzz_cont(bytes[2])) {
        return false;
    }
    if (bytes[0] == 0xE0u && second < 0xA0u) {
        return false;
    }
    if (bytes[0] == 0xEDu && second > 0x9Fu) {
        return false;
    }
    *step = 3u;
    return true;
}

static bool jdom_parse_fuzz_utf8_four(const unsigned char *bytes, size_t left, size_t *step) {
    unsigned char first;
    unsigned char second;
    if (left < 4u) {
        return false;
    }
    first = bytes[0];
    second = bytes[1];
    if (!jdom_parse_fuzz_cont(second) || !jdom_parse_fuzz_cont(bytes[2]) ||
        !jdom_parse_fuzz_cont(bytes[3])) {
        return false;
    }
    if (first == 0xF0u && second < 0x90u) {
        return false;
    }
    if (first == 0xF4u && second > 0x8Fu) {
        return false;
    }
    *step = 4u;
    return true;
}

static bool jdom_parse_fuzz_utf8_step(const unsigned char *bytes, size_t left, size_t *step) {
    unsigned char first = bytes[0];
    if (first < 0x80u) {
        *step = 1u;
        return true;
    }
    if (first >= 0xC2u && first <= 0xDFu) {
        return jdom_parse_fuzz_utf8_two(bytes, left, step);
    }
    if (first >= 0xE0u && first <= 0xEFu) {
        return jdom_parse_fuzz_utf8_three(bytes, left, step);
    }
    if (first >= 0xF0u && first <= 0xF4u) {
        return jdom_parse_fuzz_utf8_four(bytes, left, step);
    }
    return false;
}

static bool jdom_parse_fuzz_utf8_valid(const unsigned char *bytes, size_t length) {
    size_t position = 0;
    while (position < length) {
        size_t step = 0;
        if (!jdom_parse_fuzz_utf8_step(bytes + position, length - position, &step)) {
            return false;
        }
        position += step;
    }
    return true;
}

static bool jdom_parse_fuzz_in_region(const unsigned char *bytes, size_t length, const unsigned char *low,
                                      size_t span) {
    if (bytes == NULL || bytes < low) {
        return false;
    }
    if (bytes > low + span) {
        return false;
    }
    return length <= (size_t)((low + span) - bytes);
}

static bool jdom_parse_fuzz_slice_ok(core_str_t slice) {
    const unsigned char *bytes;
    bool input_ok;
    bool arena_ok;
    if (slice.len == 0u) {
        return true;
    }
    if (slice.ptr == NULL) {
        return false;
    }
    bytes = (const unsigned char *)slice.ptr;
    input_ok = jdom_parse_fuzz_in_region(bytes, slice.len, g_jdom_parse_fuzz_input_bytes,
                                         g_jdom_parse_fuzz_input_length);
    arena_ok = jdom_parse_fuzz_in_region(bytes, slice.len, g_jdom_parse_fuzz_arena_bytes,
                                         g_jdom_parse_fuzz_arena_length);
    if (!input_ok && !arena_ok) {
        return false;
    }
    return jdom_parse_fuzz_utf8_valid(bytes, slice.len);
}

static bool jdom_parse_fuzz_digit_value(unsigned char byte, uint64_t *digit) {
    if (byte < (unsigned char)'0' || byte > (unsigned char)'9') {
        return false;
    }
    *digit = (uint64_t)byte - (uint64_t)'0';
    return true;
}

static bool jdom_parse_fuzz_scan_digits(core_str_t text, size_t start, uint64_t *magnitude) {
    uint64_t value = 0;
    size_t position;
    for (position = start; position < text.len; position++) {
        unsigned char byte = (unsigned char)text.ptr[position];
        uint64_t digit = 0;
        if (!jdom_parse_fuzz_digit_value(byte, &digit)) {
            return false;
        }
        if (value > (UINT64_MAX - digit) / 10u) {
            return false;
        }
        value = value * 10u + digit;
    }
    *magnitude = value;
    return true;
}

static bool jdom_parse_fuzz_digits(core_str_t text, size_t start, uint64_t *magnitude) {
    unsigned char first = (unsigned char)text.ptr[start];
    if (first == (unsigned char)'0') {
        if (start + 1u != text.len) {
            return false;
        }
        *magnitude = 0u;
        return true;
    }
    if (first < (unsigned char)'1' || first > (unsigned char)'9') {
        return false;
    }
    return jdom_parse_fuzz_scan_digits(text, start, magnitude);
}

static bool jdom_parse_fuzz_integer(core_str_t text, uint64_t *magnitude, bool *negative) {
    size_t start = 0;
    bool is_negative = false;
    if (text.len == 0u || text.ptr == NULL) {
        return false;
    }
    if (text.ptr[0] == '-') {
        is_negative = true;
        start = 1u;
    }
    if (start >= text.len) {
        return false;
    }
    if (!jdom_parse_fuzz_digits(text, start, magnitude)) {
        return false;
    }
    *negative = is_negative;
    return true;
}

static void jdom_parse_fuzz_signed_parts(int64_t value, uint64_t *magnitude, bool *negative) {
    if (value < 0) {
        *negative = true;
        if (value == INT64_MIN) {
            *magnitude = (uint64_t)INT64_MAX + 1u;
            return;
        }
        *magnitude = (uint64_t)(-(value + 1)) + 1u;
        return;
    }
    *negative = false;
    *magnitude = (uint64_t)value;
}

static void jdom_parse_fuzz_check_u64(const json_value_t *value, core_str_t text) {
    uint64_t magnitude = 0;
    bool negative = false;
    bool integer = jdom_parse_fuzz_integer(text, &magnitude, &negative);
    uint64_t result = 0;
    bool converted = json_get_u64(value, &result);
    bool expected = integer && !negative;
    jdom_parse_fuzz_require(converted == expected);
    if (expected) {
        jdom_parse_fuzz_require(result == magnitude);
    }
}

static void jdom_parse_fuzz_check_i64(const json_value_t *value, core_str_t text) {
    uint64_t magnitude = 0;
    bool negative = false;
    bool integer = jdom_parse_fuzz_integer(text, &magnitude, &negative);
    int64_t result = 0;
    bool converted = json_get_i64(value, &result);
    bool expected = integer &&
                    (negative ? magnitude <= (uint64_t)INT64_MAX + 1u : magnitude <= (uint64_t)INT64_MAX);
    uint64_t result_magnitude = 0;
    bool result_negative = false;
    jdom_parse_fuzz_require(converted == expected);
    if (!expected) {
        return;
    }
    jdom_parse_fuzz_signed_parts(result, &result_magnitude, &result_negative);
    jdom_parse_fuzz_require(result_magnitude == magnitude);
    if (magnitude != 0u) {
        jdom_parse_fuzz_require(result_negative == negative);
    }
}

static void jdom_parse_fuzz_check_integer_values(const json_value_t *value, core_str_t text) {
    jdom_parse_fuzz_check_u64(value, text);
    jdom_parse_fuzz_check_i64(value, text);
}

static void jdom_parse_fuzz_check_string(const json_value_t *value) {
    core_str_t text = {NULL, 0};
    jdom_parse_fuzz_require(json_get_str(value, &text));
    jdom_parse_fuzz_require(jdom_parse_fuzz_slice_ok(text));
}

static void jdom_parse_fuzz_check_number_value(const json_value_t *value) {
    core_str_t text = {NULL, 0};
    jdom_parse_fuzz_require(json_number_text(value, &text));
    jdom_parse_fuzz_require(jdom_parse_fuzz_slice_ok(text));
    jdom_parse_fuzz_check_integer_values(value, text);
}

static void jdom_parse_fuzz_check_bool(const json_value_t *value) {
    bool flag = false;
    jdom_parse_fuzz_require(json_get_bool(value, &flag));
}

static void jdom_parse_fuzz_check_scalar(const json_value_t *value, json_type_t type) {
    if (type == JSON_STRING) {
        jdom_parse_fuzz_check_string(value);
        return;
    }
    if (type == JSON_NUMBER) {
        jdom_parse_fuzz_check_number_value(value);
        return;
    }
    if (type == JSON_BOOL) {
        jdom_parse_fuzz_check_bool(value);
        return;
    }
    jdom_parse_fuzz_require(type == JSON_NULL);
}

static void jdom_parse_fuzz_check_key(const json_value_t *value, size_t index, bool present) {
    core_str_t key = json_key_at(value, index);
    if (present) {
        jdom_parse_fuzz_require(key.ptr != NULL);
        jdom_parse_fuzz_require(jdom_parse_fuzz_slice_ok(key));
        return;
    }
    jdom_parse_fuzz_require(key.ptr == NULL && key.len == 0u);
}

static void jdom_parse_fuzz_push(const json_value_t *value) {
    jdom_parse_fuzz_require(g_jdom_parse_fuzz_stack_count < JDOM_PARSE_FUZZ_STACK_MAX);
    g_jdom_parse_fuzz_stack[g_jdom_parse_fuzz_stack_count] = value;
    g_jdom_parse_fuzz_stack_count++;
}

static void jdom_parse_fuzz_check_container(const json_value_t *value) {
    size_t length = json_len(value);
    bool object = json_type(value) == JSON_OBJECT;
    jdom_parse_fuzz_require(length <= g_jdom_parse_fuzz_input_length);
    for (size_t index = 0; index < length; index++) {
        const json_value_t *child = json_at(value, index);
        jdom_parse_fuzz_require(child != NULL);
        jdom_parse_fuzz_check_key(value, index, object);
        jdom_parse_fuzz_push(child);
    }
    jdom_parse_fuzz_require(json_at(value, length) == NULL);
    if (object) {
        jdom_parse_fuzz_check_key(value, length, false);
        return;
    }
    jdom_parse_fuzz_check_key(value, 0u, false);
}

static void jdom_parse_fuzz_check_node(const json_value_t *value) {
    json_type_t type = json_type(value);
    jdom_parse_fuzz_require(type >= JSON_NULL && type <= JSON_OBJECT);
    if (type == JSON_ARRAY || type == JSON_OBJECT) {
        jdom_parse_fuzz_check_container(value);
        return;
    }
    jdom_parse_fuzz_require(json_len(value) == 0u);
    jdom_parse_fuzz_require(json_at(value, 0u) == NULL);
    jdom_parse_fuzz_require(json_key_at(value, 0u).ptr == NULL);
    jdom_parse_fuzz_check_scalar(value, type);
}

static void jdom_parse_fuzz_walk(const json_value_t *root) {
    size_t visited = 0;
    g_jdom_parse_fuzz_stack_count = 0;
    jdom_parse_fuzz_push(root);
    while (g_jdom_parse_fuzz_stack_count > 0u) {
        const json_value_t *value;
        g_jdom_parse_fuzz_stack_count--;
        value = g_jdom_parse_fuzz_stack[g_jdom_parse_fuzz_stack_count];
        visited++;
        jdom_parse_fuzz_require(visited <= g_jdom_parse_fuzz_input_length);
        jdom_parse_fuzz_check_node(value);
    }
}

static bool jdom_parse_fuzz_accept(core_arena_t *arena, json_err_t status, const json_value_t *root,
                                   size_t offset) {
    if (status == JSON_OK) {
        jdom_parse_fuzz_require(root != NULL && offset == 0u);
        return true;
    }
    jdom_parse_fuzz_require(status != JSON_E_ARG);
    jdom_parse_fuzz_require(root == NULL && offset <= g_jdom_parse_fuzz_input_length);
    jdom_parse_fuzz_require(core_arena_used(arena) == 0u);
    return false;
}

static void jdom_parse_fuzz_run(const uint8_t *data, size_t size) {
    core_arena_t arena;
    const json_value_t *root = NULL;
    size_t offset = 0;
    json_err_t status;
    if (size > JDOM_PARSE_FUZZ_INPUT_MAX) {
        return;
    }
    g_jdom_parse_fuzz_input_bytes = data;
    g_jdom_parse_fuzz_input_length = size;
    jdom_parse_fuzz_require(core_arena_init(&arena, g_jdom_parse_fuzz_arena_storage,
                                            JDOM_PARSE_FUZZ_ARENA_BYTES));
    status = json_parse(&arena, (core_str_t){(const char *)data, size}, NULL, (json_output_t){&root, &offset});
    if (!jdom_parse_fuzz_accept(&arena, status, root, offset)) {
        return;
    }
    jdom_parse_fuzz_require(root != NULL && offset == 0u);
    g_jdom_parse_fuzz_arena_bytes = g_jdom_parse_fuzz_arena_storage;
    g_jdom_parse_fuzz_arena_length = core_arena_used(&arena);
    jdom_parse_fuzz_walk(root);
}

static void jdom_parse_fuzz_run_seeds(void) {
    for (size_t index = 0; index < JDOM_PARSE_FUZZ_SEED_COUNT; index++) {
        const char *seed = g_jdom_parse_fuzz_seeds[index];
        jdom_parse_fuzz_run((const uint8_t *)seed, strlen(seed));
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (!g_jdom_parse_fuzz_seeded) {
        jdom_parse_fuzz_run_seeds();
        g_jdom_parse_fuzz_seeded = true;
    }
    jdom_parse_fuzz_run(data, size);
    return 0;
}
