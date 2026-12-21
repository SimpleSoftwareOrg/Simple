#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/fmt/jpull/jpull.h"

enum {
    JPULL_CHUNK_FUZZ_HEADER_BYTES = 2,
    JPULL_CHUNK_FUZZ_INPUT_CAP = 8192,
    JPULL_CHUNK_FUZZ_SCRATCH_CAP = 8192,
    JPULL_CHUNK_FUZZ_TOKEN_CAP = 8192,
    JPULL_CHUNK_FUZZ_TEXT_CAP = 16384,
    JPULL_CHUNK_FUZZ_GUARD = 200000,
    JPULL_CHUNK_FUZZ_SIZE_MOD = 16
};

typedef struct jpull_chunk_fuzz_token_t {
    jpull_kind_t kind;
    jpull_err_t error;
    uint64_t offset;
    size_t text_start;
    size_t text_len;
    bool overlong;
} jpull_chunk_fuzz_token_t;

typedef struct jpull_chunk_fuzz_state_t {
    core_str_t input;
    const uint8_t *sizes;
    size_t size_count;
    size_t position;
    size_t chunk_index;
    size_t token_index;
    bool recording;
} jpull_chunk_fuzz_state_t;

static char g_jpull_chunk_fuzz_input[JPULL_CHUNK_FUZZ_INPUT_CAP];
static unsigned char g_jpull_chunk_fuzz_scratch[JPULL_CHUNK_FUZZ_SCRATCH_CAP];
static jpull_chunk_fuzz_token_t g_jpull_chunk_fuzz_tokens[JPULL_CHUNK_FUZZ_TOKEN_CAP];
static size_t g_jpull_chunk_fuzz_token_count;
static char g_jpull_chunk_fuzz_text[JPULL_CHUNK_FUZZ_TEXT_CAP];
static size_t g_jpull_chunk_fuzz_text_len;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void jpull_chunk_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static size_t jpull_chunk_fuzz_next_size(const uint8_t *sizes, size_t size_count, size_t chunk_index,
                                         size_t remaining) {
    size_t wanted;
    if (sizes == NULL) {
        return remaining;
    }
    wanted = (size_t)(sizes[chunk_index % size_count] % JPULL_CHUNK_FUZZ_SIZE_MOD) + 1;
    return wanted < remaining ? wanted : remaining;
}

static void jpull_chunk_fuzz_store_token(const jpull_tok_t *token) {
    jpull_chunk_fuzz_token_t *slot;
    jpull_chunk_fuzz_require(g_jpull_chunk_fuzz_token_count < JPULL_CHUNK_FUZZ_TOKEN_CAP);
    jpull_chunk_fuzz_require(g_jpull_chunk_fuzz_text_len + token->text.len <= JPULL_CHUNK_FUZZ_TEXT_CAP);
    slot = &g_jpull_chunk_fuzz_tokens[g_jpull_chunk_fuzz_token_count];
    slot->kind = token->kind;
    slot->error = token->err;
    slot->offset = token->offset;
    slot->text_start = g_jpull_chunk_fuzz_text_len;
    slot->text_len = token->text.len;
    slot->overlong = token->overlong;
    if (token->text.len > 0) {
        memcpy(g_jpull_chunk_fuzz_text + g_jpull_chunk_fuzz_text_len, token->text.ptr, token->text.len);
    }
    g_jpull_chunk_fuzz_text_len += token->text.len;
    g_jpull_chunk_fuzz_token_count++;
}

static void jpull_chunk_fuzz_compare_token(size_t index, const jpull_tok_t *token) {
    const jpull_chunk_fuzz_token_t *want;
    jpull_chunk_fuzz_require(index < g_jpull_chunk_fuzz_token_count);
    want = &g_jpull_chunk_fuzz_tokens[index];
    jpull_chunk_fuzz_require(token->kind == want->kind);
    jpull_chunk_fuzz_require(token->err == want->error);
    jpull_chunk_fuzz_require(token->offset == want->offset);
    jpull_chunk_fuzz_require(token->overlong == want->overlong);
    jpull_chunk_fuzz_require(token->text.len == want->text_len);
    if (token->text.len > 0) {
        jpull_chunk_fuzz_require(memcmp(token->text.ptr, g_jpull_chunk_fuzz_text + want->text_start,
                                        token->text.len) == 0);
    }
}

static void jpull_chunk_fuzz_feed(jpull_t *parser, jpull_chunk_fuzz_state_t *state) {
    size_t remaining = state->input.len - state->position;
    size_t size = jpull_chunk_fuzz_next_size(state->sizes, state->size_count, state->chunk_index, remaining);
    core_str_t chunk = {state->input.ptr + state->position, size};
    jpull_chunk_fuzz_require(jpull_feed(parser, chunk, state->position + size == state->input.len));
    state->position += size;
    state->chunk_index++;
}

static void jpull_chunk_fuzz_run(core_str_t input, const uint8_t *sizes, size_t size_count, bool recording) {
    jpull_t parser;
    jpull_tok_t token;
    jpull_chunk_fuzz_state_t state = {input, sizes, size_count, 0, 0, 0, recording};
    size_t guard;
    if (recording) {
        g_jpull_chunk_fuzz_token_count = 0;
        g_jpull_chunk_fuzz_text_len = 0;
    }
    jpull_chunk_fuzz_require(jpull_init(&parser, g_jpull_chunk_fuzz_scratch, sizeof g_jpull_chunk_fuzz_scratch, NULL));
    for (guard = 0; guard < JPULL_CHUNK_FUZZ_GUARD; guard++) {
        jpull_kind_t kind = jpull_next(&parser, &token);
        if (kind == JP_NEED_MORE) {
            jpull_chunk_fuzz_feed(&parser, &state);
            continue;
        }
        if (recording) {
            jpull_chunk_fuzz_store_token(&token);
        } else {
            jpull_chunk_fuzz_compare_token(state.token_index, &token);
        }
        state.token_index++;
        if (kind == JP_END || kind == JP_ERROR) {
            jpull_chunk_fuzz_require(recording || state.token_index == g_jpull_chunk_fuzz_token_count);
            return;
        }
    }
    jpull_chunk_fuzz_require(false);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t input;
    size_t document_size;
    if (size < JPULL_CHUNK_FUZZ_HEADER_BYTES ||
        size > JPULL_CHUNK_FUZZ_HEADER_BYTES + JPULL_CHUNK_FUZZ_INPUT_CAP) {
        return 0;
    }
    document_size = size - JPULL_CHUNK_FUZZ_HEADER_BYTES;
    if (document_size > 0) {
        memcpy(g_jpull_chunk_fuzz_input, data + JPULL_CHUNK_FUZZ_HEADER_BYTES, document_size);
    }
    input = (core_str_t){g_jpull_chunk_fuzz_input, document_size};
    jpull_chunk_fuzz_run(input, NULL, 0, true);
    jpull_chunk_fuzz_run(input, data, JPULL_CHUNK_FUZZ_HEADER_BYTES, false);
    return 0;
}
