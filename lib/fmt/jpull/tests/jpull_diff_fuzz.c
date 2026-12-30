#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jpull/jpull.h"

enum {
    JPULL_DIFF_FUZZ_INPUT_CAP = 8192,
    JPULL_DIFF_FUZZ_SCRATCH_CAP = 8192,
    JPULL_DIFF_FUZZ_ARENA_CAP = 1048576,
    JPULL_DIFF_FUZZ_MAX_DEPTH = JPULL_DEPTH_CAP + 2,
    JPULL_DIFF_FUZZ_KEY_CAP = 4096,
    JPULL_DIFF_FUZZ_POOL_CAP = 16384,
    JPULL_DIFF_FUZZ_GUARD = 200000
};

typedef struct jpull_diff_fuzz_keys_t {
    char pool[JPULL_DIFF_FUZZ_POOL_CAP];
    size_t key_end[JPULL_DIFF_FUZZ_KEY_CAP];
    size_t frame_start[JPULL_DIFF_FUZZ_MAX_DEPTH];
    size_t key_count;
    size_t pool_len;
    size_t depth;
    uint64_t duplicate_offset;
    bool duplicate;
    bool lost;
} jpull_diff_fuzz_keys_t;

typedef struct jpull_diff_fuzz_result_t {
    jpull_kind_t end_kind;
    jpull_err_t error;
    uint64_t offset;
    bool ended;
} jpull_diff_fuzz_result_t;

static char g_jpull_diff_fuzz_input[JPULL_DIFF_FUZZ_INPUT_CAP];
static unsigned char g_jpull_diff_fuzz_scratch[JPULL_DIFF_FUZZ_SCRATCH_CAP];
static unsigned char g_jpull_diff_fuzz_arena[JPULL_DIFF_FUZZ_ARENA_CAP];
static jpull_diff_fuzz_keys_t g_jpull_diff_fuzz_keys;
static const json_limits_t g_jpull_diff_fuzz_limits = {
    JPULL_MAX_DEPTH,
    JSON_MAX_INPUT,
    SIZE_MAX,
    SIZE_MAX
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void jpull_diff_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool jpull_diff_fuzz_key_equal(size_t index, core_str_t text) {
    size_t start = index == 0 ? 0 : g_jpull_diff_fuzz_keys.key_end[index - 1];
    size_t length = g_jpull_diff_fuzz_keys.key_end[index] - start;
    if (length != text.len) {
        return false;
    }
    return length == 0 || memcmp(g_jpull_diff_fuzz_keys.pool + start, text.ptr, length) == 0;
}

static void jpull_diff_fuzz_track_key(const jpull_tok_t *token) {
    size_t first = g_jpull_diff_fuzz_keys.frame_start[g_jpull_diff_fuzz_keys.depth - 1];
    size_t index;
    if (g_jpull_diff_fuzz_keys.lost || g_jpull_diff_fuzz_keys.depth == 0) {
        g_jpull_diff_fuzz_keys.lost = true;
        return;
    }
    for (index = first; index < g_jpull_diff_fuzz_keys.key_count; index++) {
        if (jpull_diff_fuzz_key_equal(index, token->text)) {
            if (!g_jpull_diff_fuzz_keys.duplicate) {
                g_jpull_diff_fuzz_keys.duplicate = true;
                g_jpull_diff_fuzz_keys.duplicate_offset = token->offset;
            }
            return;
        }
    }
    if (g_jpull_diff_fuzz_keys.key_count >= JPULL_DIFF_FUZZ_KEY_CAP ||
        g_jpull_diff_fuzz_keys.pool_len + token->text.len > JPULL_DIFF_FUZZ_POOL_CAP) {
        g_jpull_diff_fuzz_keys.lost = true;
        return;
    }
    if (token->text.len > 0) {
        memcpy(g_jpull_diff_fuzz_keys.pool + g_jpull_diff_fuzz_keys.pool_len, token->text.ptr, token->text.len);
    }
    g_jpull_diff_fuzz_keys.pool_len += token->text.len;
    g_jpull_diff_fuzz_keys.key_end[g_jpull_diff_fuzz_keys.key_count] = g_jpull_diff_fuzz_keys.pool_len;
    g_jpull_diff_fuzz_keys.key_count++;
}

static void jpull_diff_fuzz_track(const jpull_tok_t *token) {
    if (token->kind == JP_BEGIN_OBJ || token->kind == JP_BEGIN_ARR) {
        if (g_jpull_diff_fuzz_keys.depth >= JPULL_DIFF_FUZZ_MAX_DEPTH) {
            g_jpull_diff_fuzz_keys.lost = true;
            return;
        }
        g_jpull_diff_fuzz_keys.frame_start[g_jpull_diff_fuzz_keys.depth] = g_jpull_diff_fuzz_keys.key_count;
        g_jpull_diff_fuzz_keys.depth++;
    } else if (token->kind == JP_END_OBJ || token->kind == JP_END_ARR) {
        if (g_jpull_diff_fuzz_keys.depth == 0) {
            g_jpull_diff_fuzz_keys.lost = true;
            return;
        }
        g_jpull_diff_fuzz_keys.depth--;
        g_jpull_diff_fuzz_keys.key_count = g_jpull_diff_fuzz_keys.frame_start[g_jpull_diff_fuzz_keys.depth];
        if (g_jpull_diff_fuzz_keys.key_count == 0) {
            g_jpull_diff_fuzz_keys.pool_len = 0;
        } else {
            g_jpull_diff_fuzz_keys.pool_len = g_jpull_diff_fuzz_keys.key_end[g_jpull_diff_fuzz_keys.key_count - 1];
        }
    } else if (token->kind == JP_KEY) {
        jpull_diff_fuzz_track_key(token);
    }
}

static void jpull_diff_fuzz_scan(core_str_t input, jpull_diff_fuzz_result_t *result) {
    jpull_t parser;
    jpull_tok_t token;
    size_t guard;
    memset(&g_jpull_diff_fuzz_keys, 0, sizeof g_jpull_diff_fuzz_keys);
    result->ended = false;
    result->end_kind = JP_ERROR;
    result->error = JPULL_E_ARG;
    result->offset = 0;
    jpull_diff_fuzz_require(jpull_init(&parser, g_jpull_diff_fuzz_scratch, sizeof g_jpull_diff_fuzz_scratch, NULL));
    jpull_diff_fuzz_require(jpull_next(&parser, &token) == JP_NEED_MORE);
    jpull_diff_fuzz_require(jpull_feed(&parser, input, true));
    for (guard = 0; guard < JPULL_DIFF_FUZZ_GUARD; guard++) {
        jpull_kind_t kind = jpull_next(&parser, &token);
        if (kind == JP_NEED_MORE) {
            return;
        }
        if (kind == JP_END || kind == JP_ERROR) {
            result->ended = true;
            result->end_kind = kind;
            result->error = token.err;
            result->offset = token.offset;
            return;
        }
        jpull_diff_fuzz_track(&token);
    }
    jpull_diff_fuzz_require(false);
}

static jpull_err_t jpull_diff_fuzz_map(json_err_t error) {
    switch (error) {
    case JSON_OK:
        return JPULL_OK;
    case JSON_E_SYNTAX:
        return JPULL_E_SYNTAX;
    case JSON_E_DEPTH:
        return JPULL_E_DEPTH;
    case JSON_E_LIMIT:
        return JPULL_E_LIMIT;
    case JSON_E_NOMEM:
        return JPULL_E_NOMEM;
    case JSON_E_UTF8:
        return JPULL_E_UTF8;
    case JSON_E_NUMBER:
        return JPULL_E_NUMBER;
    default:
        return JPULL_E_ARG;
    }
}

static void jpull_diff_fuzz_compare(const jpull_diff_fuzz_result_t *result, json_err_t jdom_error,
                                    size_t jdom_offset) {
    jpull_err_t expected_error;
    uint64_t expected_offset;
    if (g_jpull_diff_fuzz_keys.duplicate) {
        expected_error = JPULL_E_SYNTAX;
        expected_offset = g_jpull_diff_fuzz_keys.duplicate_offset;
    } else if (result->end_kind == JP_END) {
        jpull_diff_fuzz_require(jdom_error == JSON_OK);
        return;
    } else {
        jpull_diff_fuzz_require(result->ended && result->end_kind == JP_ERROR && result->error != JPULL_OK);
        expected_error = result->error;
        expected_offset = result->offset;
    }
    jpull_diff_fuzz_require(jdom_error != JSON_OK);
    jpull_diff_fuzz_require(jpull_diff_fuzz_map(jdom_error) == expected_error);
    jpull_diff_fuzz_require(jdom_offset == expected_offset);
}

static void jpull_diff_fuzz_check(core_str_t input) {
    jpull_diff_fuzz_result_t result;
    const json_value_t *root = NULL;
    size_t jdom_offset = 0;
    json_err_t jdom_error;
    core_arena_t arena;
    jpull_diff_fuzz_scan(input, &result);
    jpull_diff_fuzz_require(result.ended && !g_jpull_diff_fuzz_keys.lost);
    jpull_diff_fuzz_require(core_arena_init(&arena, g_jpull_diff_fuzz_arena, sizeof g_jpull_diff_fuzz_arena));
    jdom_error = json_parse(&arena, input, &g_jpull_diff_fuzz_limits, (json_output_t){&root, &jdom_offset});
    jpull_diff_fuzz_compare(&result, jdom_error, jdom_offset);
    jpull_diff_fuzz_require((jdom_error == JSON_OK) == (root != NULL));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t input;
    if (size > JPULL_DIFF_FUZZ_INPUT_CAP) {
        return 0;
    }
    if (size > 0) {
        memcpy(g_jpull_diff_fuzz_input, data, size);
    }
    input = (core_str_t){g_jpull_diff_fuzz_input, size};
    jpull_diff_fuzz_check(input);
    return 0;
}
