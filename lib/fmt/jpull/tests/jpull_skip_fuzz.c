#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/fmt/jpull/jpull.h"

enum {
    JPULL_SKIP_FUZZ_HEADER_BYTES = 2,
    JPULL_SKIP_FUZZ_INPUT_CAP = 8192,
    JPULL_SKIP_FUZZ_SCRATCH_CAP = 8192,
    JPULL_SKIP_FUZZ_TOKEN_CAP = 8192,
    JPULL_SKIP_FUZZ_TEXT_CAP = 16384,
    JPULL_SKIP_FUZZ_GUARD = 200000,
    JPULL_SKIP_FUZZ_DEPTH_CAP = JPULL_DEPTH_CAP + 1,
    JPULL_SKIP_FUZZ_NO_INDEX = JPULL_SKIP_FUZZ_TOKEN_CAP + 1
};

typedef struct jpull_skip_fuzz_token_t {
    jpull_kind_t kind;
    jpull_err_t error;
    uint64_t offset;
    size_t text_start;
    size_t text_len;
    size_t value_depth;
    size_t next_index;
    bool overlong;
    bool value_start;
} jpull_skip_fuzz_token_t;

static char g_jpull_skip_fuzz_input[JPULL_SKIP_FUZZ_INPUT_CAP];
static unsigned char g_jpull_skip_fuzz_scratch[JPULL_SKIP_FUZZ_SCRATCH_CAP];
static jpull_skip_fuzz_token_t g_jpull_skip_fuzz_tokens[JPULL_SKIP_FUZZ_TOKEN_CAP];
static size_t g_jpull_skip_fuzz_token_count;
static char g_jpull_skip_fuzz_text[JPULL_SKIP_FUZZ_TEXT_CAP];
static size_t g_jpull_skip_fuzz_text_len;
static size_t g_jpull_skip_fuzz_value_counts[JPULL_SKIP_FUZZ_DEPTH_CAP];
static size_t g_jpull_skip_fuzz_stack[JPULL_SKIP_FUZZ_DEPTH_CAP];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void jpull_skip_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool jpull_skip_fuzz_open_kind(jpull_kind_t kind) {
    return kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR;
}

static bool jpull_skip_fuzz_close_kind(jpull_kind_t kind) {
    return kind == JP_END_OBJ || kind == JP_END_ARR;
}

static bool jpull_skip_fuzz_value_kind(jpull_kind_t kind) {
    return kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR || kind == JP_STRING || kind == JP_NUMBER ||
           kind == JP_TRUE || kind == JP_FALSE || kind == JP_NULL;
}

static void jpull_skip_fuzz_open(jpull_t *parser, core_str_t input, jpull_tok_t *token) {
    jpull_skip_fuzz_require(jpull_init(parser, g_jpull_skip_fuzz_scratch, sizeof g_jpull_skip_fuzz_scratch, NULL));
    jpull_skip_fuzz_require(jpull_next(parser, token) == JP_NEED_MORE);
    jpull_skip_fuzz_require(jpull_feed(parser, input, true));
}

static size_t jpull_skip_fuzz_store(const jpull_tok_t *token, size_t value_depth, bool value_start) {
    jpull_skip_fuzz_token_t *slot;
    size_t index = g_jpull_skip_fuzz_token_count;
    jpull_skip_fuzz_require(index < JPULL_SKIP_FUZZ_TOKEN_CAP);
    jpull_skip_fuzz_require(g_jpull_skip_fuzz_text_len + token->text.len <= JPULL_SKIP_FUZZ_TEXT_CAP);
    slot = &g_jpull_skip_fuzz_tokens[index];
    slot->kind = token->kind;
    slot->error = token->err;
    slot->offset = token->offset;
    slot->text_start = g_jpull_skip_fuzz_text_len;
    slot->text_len = token->text.len;
    slot->overlong = token->overlong;
    slot->value_depth = value_depth;
    slot->value_start = value_start;
    slot->next_index = JPULL_SKIP_FUZZ_NO_INDEX;
    if (token->text.len > 0) {
        memcpy(g_jpull_skip_fuzz_text + g_jpull_skip_fuzz_text_len, token->text.ptr, token->text.len);
    }
    g_jpull_skip_fuzz_text_len += token->text.len;
    g_jpull_skip_fuzz_token_count++;
    return index;
}

static bool jpull_skip_fuzz_scan_token(jpull_kind_t kind, const jpull_tok_t *token, size_t *depth,
                                       size_t *stack_size) {
    size_t index;
    if (kind == JP_NEED_MORE) {
        return true;
    }
    index = jpull_skip_fuzz_store(token, *depth, jpull_skip_fuzz_value_kind(kind));
    if (jpull_skip_fuzz_open_kind(kind)) {
        jpull_skip_fuzz_require(*stack_size < JPULL_SKIP_FUZZ_DEPTH_CAP);
        g_jpull_skip_fuzz_stack[*stack_size] = index;
        *stack_size += 1;
        *depth += 1;
    } else if (jpull_skip_fuzz_close_kind(kind)) {
        jpull_skip_fuzz_require(*stack_size > 0 && *depth > 0);
        *stack_size -= 1;
        g_jpull_skip_fuzz_tokens[g_jpull_skip_fuzz_stack[*stack_size]].next_index = index + 1;
        *depth -= 1;
    } else if (jpull_skip_fuzz_value_kind(kind)) {
        g_jpull_skip_fuzz_tokens[index].next_index = index + 1;
    }
    return kind == JP_END || kind == JP_ERROR;
}

static void jpull_skip_fuzz_scan(core_str_t input) {
    jpull_t parser;
    jpull_tok_t token;
    size_t depth = 0;
    size_t stack_size = 0;
    size_t guard;
    g_jpull_skip_fuzz_token_count = 0;
    g_jpull_skip_fuzz_text_len = 0;
    jpull_skip_fuzz_open(&parser, input, &token);
    for (guard = 0; guard < JPULL_SKIP_FUZZ_GUARD; guard++) {
        jpull_kind_t kind = jpull_next(&parser, &token);
        if (jpull_skip_fuzz_scan_token(kind, &token, &depth, &stack_size)) {
            return;
        }
    }
    jpull_skip_fuzz_require(false);
}

static void jpull_skip_fuzz_count_values(void) {
    size_t index;
    for (index = 0; index < JPULL_SKIP_FUZZ_DEPTH_CAP; index++) {
        g_jpull_skip_fuzz_value_counts[index] = 0;
    }
    for (index = 0; index < g_jpull_skip_fuzz_token_count; index++) {
        const jpull_skip_fuzz_token_t *token = &g_jpull_skip_fuzz_tokens[index];
        if (token->value_start && token->next_index != JPULL_SKIP_FUZZ_NO_INDEX &&
            token->value_depth < JPULL_SKIP_FUZZ_DEPTH_CAP) {
            g_jpull_skip_fuzz_value_counts[token->value_depth]++;
        }
    }
}

static size_t jpull_skip_fuzz_find_depth(uint8_t selector) {
    size_t target = (size_t)selector % JPULL_SKIP_FUZZ_DEPTH_CAP;
    size_t offset;
    for (offset = 0; offset < JPULL_SKIP_FUZZ_DEPTH_CAP; offset++) {
        size_t depth = (target + offset) % JPULL_SKIP_FUZZ_DEPTH_CAP;
        if (g_jpull_skip_fuzz_value_counts[depth] > 0) {
            return depth;
        }
    }
    return JPULL_SKIP_FUZZ_DEPTH_CAP;
}

static bool jpull_skip_fuzz_find_value(size_t target_depth, size_t occurrence, size_t *start_index,
                                       size_t *next_index) {
    size_t seen = 0;
    size_t index;
    for (index = 0; index < g_jpull_skip_fuzz_token_count; index++) {
        const jpull_skip_fuzz_token_t *token = &g_jpull_skip_fuzz_tokens[index];
        if (!token->value_start || token->next_index == JPULL_SKIP_FUZZ_NO_INDEX ||
            token->value_depth != target_depth) {
            continue;
        }
        if (seen == occurrence) {
            *start_index = index;
            *next_index = token->next_index;
            return true;
        }
        seen++;
    }
    return false;
}

static bool jpull_skip_fuzz_select(const uint8_t *controls, size_t *start_index, size_t *next_index) {
    size_t target_depth;
    size_t occurrence;
    jpull_skip_fuzz_count_values();
    target_depth = jpull_skip_fuzz_find_depth(controls[0]);
    if (target_depth == JPULL_SKIP_FUZZ_DEPTH_CAP) {
        return false;
    }
    occurrence = (size_t)controls[1] % g_jpull_skip_fuzz_value_counts[target_depth];
    return jpull_skip_fuzz_find_value(target_depth, occurrence, start_index, next_index);
}

static void jpull_skip_fuzz_compare(size_t index, const jpull_tok_t *token) {
    const jpull_skip_fuzz_token_t *want;
    jpull_skip_fuzz_require(index < g_jpull_skip_fuzz_token_count);
    want = &g_jpull_skip_fuzz_tokens[index];
    jpull_skip_fuzz_require(token->kind == want->kind);
    jpull_skip_fuzz_require(token->err == want->error);
    jpull_skip_fuzz_require(token->offset == want->offset);
    jpull_skip_fuzz_require(token->overlong == want->overlong);
    jpull_skip_fuzz_require(token->text.len == want->text_len);
    if (token->text.len > 0) {
        jpull_skip_fuzz_require(memcmp(token->text.ptr, g_jpull_skip_fuzz_text + want->text_start,
                                       token->text.len) == 0);
    }
}

static bool jpull_skip_fuzz_skip_step(jpull_kind_t kind, size_t *index, size_t *skip_depth, size_t next_index) {
    if (jpull_skip_fuzz_open_kind(kind)) {
        *skip_depth += 1;
    } else if (jpull_skip_fuzz_close_kind(kind)) {
        jpull_skip_fuzz_require(*skip_depth > 0);
        *skip_depth -= 1;
    }
    *index += 1;
    if (*skip_depth == 0) {
        jpull_skip_fuzz_require(*index == next_index);
        return false;
    }
    return true;
}

static void jpull_skip_fuzz_verify(core_str_t input, size_t start_index, size_t next_index) {
    jpull_t parser;
    jpull_tok_t token;
    size_t index = 0;
    size_t skip_depth = 0;
    bool skipping = false;
    size_t guard;
    jpull_skip_fuzz_open(&parser, input, &token);
    for (guard = 0; guard < JPULL_SKIP_FUZZ_GUARD; guard++) {
        jpull_kind_t kind = jpull_next(&parser, &token);
        if (skipping) {
            skipping = jpull_skip_fuzz_skip_step(kind, &index, &skip_depth, next_index);
            continue;
        }
        jpull_skip_fuzz_compare(index, &token);
        if (index == start_index && jpull_skip_fuzz_open_kind(kind)) {
            skipping = true;
            skip_depth = 1;
        }
        index++;
        if (kind == JP_END || kind == JP_ERROR) {
            jpull_skip_fuzz_require(index == g_jpull_skip_fuzz_token_count);
            return;
        }
    }
    jpull_skip_fuzz_require(false);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t input;
    size_t document_size;
    size_t start_index = 0;
    size_t next_index = 0;
    if (size < JPULL_SKIP_FUZZ_HEADER_BYTES ||
        size > JPULL_SKIP_FUZZ_HEADER_BYTES + JPULL_SKIP_FUZZ_INPUT_CAP) {
        return 0;
    }
    document_size = size - JPULL_SKIP_FUZZ_HEADER_BYTES;
    if (document_size > 0) {
        memcpy(g_jpull_skip_fuzz_input, data + JPULL_SKIP_FUZZ_HEADER_BYTES, document_size);
    }
    input = (core_str_t){g_jpull_skip_fuzz_input, document_size};
    jpull_skip_fuzz_scan(input);
    if (jpull_skip_fuzz_select(data, &start_index, &next_index)) {
        jpull_skip_fuzz_verify(input, start_index, next_index);
    }
    return 0;
}
