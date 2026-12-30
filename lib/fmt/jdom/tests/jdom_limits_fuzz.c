#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"

enum {
    JDOM_LIMITS_FUZZ_HEADER_BYTES = 3,
    JDOM_LIMITS_FUZZ_INPUT_MAX = 8192,
    JDOM_LIMITS_FUZZ_ARENA_BYTES = 1 << 21,
    JDOM_LIMITS_FUZZ_OUTPUT_BYTES = 1 << 17,
    JDOM_LIMITS_FUZZ_DEPTH_COUNT = 11,
    JDOM_LIMITS_FUZZ_STRING_COUNT = 22,
    JDOM_LIMITS_FUZZ_ARENA_COUNT = 21,
    JDOM_LIMITS_FUZZ_SEED_COUNT = 4
};

static const size_t g_jdom_limits_fuzz_depths[JDOM_LIMITS_FUZZ_DEPTH_COUNT] = {
    0u, 1u, 2u, 3u, 4u, 8u, 16u, 32u, 63u, 64u, 65u
};

static const size_t g_jdom_limits_fuzz_strings[JDOM_LIMITS_FUZZ_STRING_COUNT] = {
    0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 12u, 15u, 16u, 31u, 32u, 63u, 64u, 127u, 128u, 255u, 256u, 1024u, 1048576u
};

static const size_t g_jdom_limits_fuzz_arenas[JDOM_LIMITS_FUZZ_ARENA_COUNT] = {
    0u, 1u, 2u, 4u, 8u, 16u, 32u, 64u, 128u, 256u, 512u, 1024u, 2048u, 4096u, 8192u, 16384u,
    32768u, 65536u, 262144u, 1048576u, 2097152u
};

static _Alignas(64) unsigned char g_jdom_limits_fuzz_arena_storage[JDOM_LIMITS_FUZZ_ARENA_BYTES];
static char g_jdom_limits_fuzz_output_one[JDOM_LIMITS_FUZZ_OUTPUT_BYTES];
static char g_jdom_limits_fuzz_output_two[JDOM_LIMITS_FUZZ_OUTPUT_BYTES];
static core_str_t g_jdom_limits_fuzz_document;
static json_limits_t g_jdom_limits_fuzz_limits;
static size_t g_jdom_limits_fuzz_arena_capacity;
static const json_value_t *g_jdom_limits_fuzz_root;
static size_t g_jdom_limits_fuzz_offset;
static json_err_t g_jdom_limits_fuzz_small_status;
static size_t g_jdom_limits_fuzz_small_offset;
static size_t g_jdom_limits_fuzz_small_length;
static bool g_jdom_limits_fuzz_small_ok;
static bool g_jdom_limits_fuzz_large_ok;
static bool g_jdom_limits_fuzz_seeded;

static const char *const g_jdom_limits_fuzz_seeds[JDOM_LIMITS_FUZZ_SEED_COUNT] = {
    "\x04\x08\x13{\"a\":[1,-0,18446744073709551615,-9223372036854775808],\"b\":\"x\\u00e9\"}",
    "\x04\x00\x00[]",
    "\x00\x1f\x13[[[]]]",
    "\x04\x01\x13{\"ab\":1}"
};

static void jdom_limits_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void jdom_limits_fuzz_write(const json_value_t *value, char *storage, size_t *written) {
    core_buf_t buffer;
    jdom_limits_fuzz_require(core_buf_init(&buffer, storage, JDOM_LIMITS_FUZZ_OUTPUT_BYTES));
    jdom_limits_fuzz_require(json_write(&buffer, value));
    jdom_limits_fuzz_require(!core_buf_overflow(&buffer));
    *written = core_buf_len(&buffer);
}

static void jdom_limits_fuzz_parse_small(void) {
    core_arena_t arena;
    jdom_limits_fuzz_require(core_arena_init(&arena, g_jdom_limits_fuzz_arena_storage,
                                             g_jdom_limits_fuzz_arena_capacity));
    g_jdom_limits_fuzz_root = NULL;
    g_jdom_limits_fuzz_small_offset = 0;
    g_jdom_limits_fuzz_small_status = json_parse(&arena, g_jdom_limits_fuzz_document, &g_jdom_limits_fuzz_limits,
                                                 (json_output_t){&g_jdom_limits_fuzz_root, &g_jdom_limits_fuzz_small_offset});
    if (g_jdom_limits_fuzz_small_status != JSON_OK) {
        jdom_limits_fuzz_require(g_jdom_limits_fuzz_root == NULL);
        jdom_limits_fuzz_require(g_jdom_limits_fuzz_small_offset <= g_jdom_limits_fuzz_document.len);
        jdom_limits_fuzz_require(core_arena_used(&arena) == 0u);
        g_jdom_limits_fuzz_small_ok = false;
        return;
    }
    jdom_limits_fuzz_require(g_jdom_limits_fuzz_root != NULL && g_jdom_limits_fuzz_small_offset == 0u);
    g_jdom_limits_fuzz_small_ok = true;
    jdom_limits_fuzz_write(g_jdom_limits_fuzz_root, g_jdom_limits_fuzz_output_one,
                           &g_jdom_limits_fuzz_small_length);
}

static void jdom_limits_fuzz_compare(void) {
    size_t large_length = 0;
    jdom_limits_fuzz_write(g_jdom_limits_fuzz_root, g_jdom_limits_fuzz_output_two, &large_length);
    jdom_limits_fuzz_require(large_length == g_jdom_limits_fuzz_small_length);
    jdom_limits_fuzz_require(large_length == 0u ||
                             memcmp(g_jdom_limits_fuzz_output_one, g_jdom_limits_fuzz_output_two,
                                    large_length) == 0);
}

static void jdom_limits_fuzz_check_large_failure(core_arena_t *arena, json_err_t status,
                                                 const json_value_t *root, size_t offset) {
    jdom_limits_fuzz_require(root == NULL && offset <= g_jdom_limits_fuzz_document.len);
    jdom_limits_fuzz_require(core_arena_used(arena) == 0u);
    jdom_limits_fuzz_require(!g_jdom_limits_fuzz_small_ok);
    jdom_limits_fuzz_require(status != JSON_E_ARG && status != JSON_E_LIMIT && status != JSON_E_NOMEM);
    g_jdom_limits_fuzz_large_ok = false;
}

static void jdom_limits_fuzz_parse_large(void) {
    core_arena_t arena;
    json_err_t status;
    jdom_limits_fuzz_require(core_arena_init(&arena, g_jdom_limits_fuzz_arena_storage,
                                             JDOM_LIMITS_FUZZ_ARENA_BYTES));
    g_jdom_limits_fuzz_root = NULL;
    g_jdom_limits_fuzz_offset = 0;
    status = json_parse(&arena, g_jdom_limits_fuzz_document, NULL,
                        (json_output_t){&g_jdom_limits_fuzz_root, &g_jdom_limits_fuzz_offset});
    if (status != JSON_OK) {
        jdom_limits_fuzz_check_large_failure(&arena, status, g_jdom_limits_fuzz_root, g_jdom_limits_fuzz_offset);
        return;
    }
    jdom_limits_fuzz_require(g_jdom_limits_fuzz_root != NULL && g_jdom_limits_fuzz_offset == 0u);
    g_jdom_limits_fuzz_large_ok = true;
    if (g_jdom_limits_fuzz_small_ok) {
        jdom_limits_fuzz_compare();
    }
}

static void jdom_limits_fuzz_inside(unsigned char byte, bool *escaped, bool *in_string) {
    if (*escaped) {
        *escaped = false;
        return;
    }
    if (byte == '\\') {
        *escaped = true;
        return;
    }
    if (byte == '"') {
        *in_string = false;
    }
}

static void jdom_limits_fuzz_outside(unsigned char byte, size_t *depth, bool *in_string) {
    if (byte == '"') {
        *in_string = true;
        return;
    }
    if (byte == '[' || byte == '{') {
        *depth = *depth + 1u;
        return;
    }
    if (byte == ']' || byte == '}') {
        if (*depth != 0u) {
            *depth = *depth - 1u;
        }
    }
}

static void jdom_limits_fuzz_note_byte(unsigned char byte, size_t *depth, bool *in_string, bool *escaped) {
    if (*in_string) {
        jdom_limits_fuzz_inside(byte, escaped, in_string);
        return;
    }
    jdom_limits_fuzz_outside(byte, depth, in_string);
}

static size_t jdom_limits_fuzz_depth_before(core_str_t document, size_t offset) {
    size_t depth = 0;
    size_t position;
    bool in_string = false;
    bool escaped = false;
    for (position = 0; position < offset; position++) {
        jdom_limits_fuzz_note_byte((unsigned char)document.ptr[position], &depth, &in_string, &escaped);
    }
    return depth;
}

static void jdom_limits_fuzz_check_depth(void) {
    unsigned char byte;
    size_t depth;
    jdom_limits_fuzz_require(g_jdom_limits_fuzz_small_offset < g_jdom_limits_fuzz_document.len);
    byte = (unsigned char)g_jdom_limits_fuzz_document.ptr[g_jdom_limits_fuzz_small_offset];
    depth = jdom_limits_fuzz_depth_before(g_jdom_limits_fuzz_document, g_jdom_limits_fuzz_small_offset);
    jdom_limits_fuzz_require(byte == '[' || byte == '{');
    jdom_limits_fuzz_require(depth == g_jdom_limits_fuzz_limits.max_depth);
}

static void jdom_limits_fuzz_check_limit(void) {
    if (g_jdom_limits_fuzz_limits.max_depth > JSON_MAX_DEPTH) {
        jdom_limits_fuzz_require(g_jdom_limits_fuzz_small_offset == 0u);
        return;
    }
    jdom_limits_fuzz_require(g_jdom_limits_fuzz_small_offset < g_jdom_limits_fuzz_document.len);
    jdom_limits_fuzz_require((unsigned char)g_jdom_limits_fuzz_document.ptr[g_jdom_limits_fuzz_small_offset] == '"');
}

static void jdom_limits_fuzz_check_refusal(void) {
    jdom_limits_fuzz_require(g_jdom_limits_fuzz_small_offset <= g_jdom_limits_fuzz_document.len);
    if (g_jdom_limits_fuzz_small_status == JSON_E_DEPTH) {
        jdom_limits_fuzz_check_depth();
        return;
    }
    if (g_jdom_limits_fuzz_small_status == JSON_E_LIMIT) {
        jdom_limits_fuzz_check_limit();
        return;
    }
    if (g_jdom_limits_fuzz_small_status == JSON_E_NOMEM) {
        jdom_limits_fuzz_require(g_jdom_limits_fuzz_arena_capacity < JDOM_LIMITS_FUZZ_ARENA_BYTES);
        return;
    }
    jdom_limits_fuzz_require(!g_jdom_limits_fuzz_large_ok);
}

static void jdom_limits_fuzz_run(const uint8_t *data, size_t size) {
    json_limits_t limits;
    if (size < JDOM_LIMITS_FUZZ_HEADER_BYTES || size > JDOM_LIMITS_FUZZ_INPUT_MAX) {
        return;
    }
    g_jdom_limits_fuzz_document.ptr = (const char *)data + JDOM_LIMITS_FUZZ_HEADER_BYTES;
    g_jdom_limits_fuzz_document.len = size - JDOM_LIMITS_FUZZ_HEADER_BYTES;
    limits = json_limits_default();
    limits.max_depth = g_jdom_limits_fuzz_depths[data[0] % JDOM_LIMITS_FUZZ_DEPTH_COUNT];
    limits.max_string = g_jdom_limits_fuzz_strings[data[1] % JDOM_LIMITS_FUZZ_STRING_COUNT];
    g_jdom_limits_fuzz_limits = limits;
    g_jdom_limits_fuzz_arena_capacity = g_jdom_limits_fuzz_arenas[data[2] % JDOM_LIMITS_FUZZ_ARENA_COUNT];
    jdom_limits_fuzz_parse_small();
    jdom_limits_fuzz_parse_large();
    if (!g_jdom_limits_fuzz_small_ok) {
        jdom_limits_fuzz_check_refusal();
    }
}

static void jdom_limits_fuzz_run_seeds(void) {
    for (size_t index = 0; index < JDOM_LIMITS_FUZZ_SEED_COUNT; index++) {
        const char *seed = g_jdom_limits_fuzz_seeds[index];
        jdom_limits_fuzz_run((const uint8_t *)seed, strlen(seed));
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (!g_jdom_limits_fuzz_seeded) {
        jdom_limits_fuzz_run_seeds();
        g_jdom_limits_fuzz_seeded = true;
    }
    jdom_limits_fuzz_run(data, size);
    return 0;
}
