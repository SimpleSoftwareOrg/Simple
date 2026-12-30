#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"

enum {
    JW_FUZZ_INPUT_MAX = 1024u,
    JW_FUZZ_BUFFER_MAX = 1024u,
    JW_FUZZ_GUARD_BYTES = 32u,
    JW_FUZZ_GUARD = 0xA5u,
    JW_FUZZ_STEPS_MAX = 144u,
    JW_FUZZ_TOKENS_MAX = 144u,
    JW_FUZZ_SLICE_MAX = 24u,
    JW_FUZZ_ARENA_BYTES = 1u << 20,
    JW_FUZZ_CAPACITY_BYTES = 2u
};

typedef enum jw_fuzz_op {
    JW_FUZZ_OP_OBJECT_BEGIN = 0,
    JW_FUZZ_OP_OBJECT_END,
    JW_FUZZ_OP_ARRAY_BEGIN,
    JW_FUZZ_OP_ARRAY_END,
    JW_FUZZ_OP_KEY,
    JW_FUZZ_OP_STRING,
    JW_FUZZ_OP_I64,
    JW_FUZZ_OP_U64,
    JW_FUZZ_OP_BOOL,
    JW_FUZZ_OP_NULL,
    JW_FUZZ_OP_COUNT
} jw_fuzz_op_t;

typedef enum jw_fuzz_token_kind {
    JW_FUZZ_TOKEN_OBJECT_BEGIN,
    JW_FUZZ_TOKEN_OBJECT_END,
    JW_FUZZ_TOKEN_ARRAY_BEGIN,
    JW_FUZZ_TOKEN_ARRAY_END,
    JW_FUZZ_TOKEN_KEY,
    JW_FUZZ_TOKEN_STRING,
    JW_FUZZ_TOKEN_I64,
    JW_FUZZ_TOKEN_U64,
    JW_FUZZ_TOKEN_BOOL,
    JW_FUZZ_TOKEN_NULL
} jw_fuzz_token_kind_t;

typedef struct jw_fuzz_reader {
    const char *bytes;
    size_t size;
    size_t cursor;
} jw_fuzz_reader_t;

typedef struct jw_fuzz_token {
    jw_fuzz_token_kind_t kind;
    core_str_t text;
    size_t depth;
    int64_t signed_value;
    uint64_t unsigned_value;
    bool bool_value;
} jw_fuzz_token_t;

typedef struct jw_fuzz_walk_frame {
    const json_value_t *node;
    size_t next_child;
    bool is_object;
} jw_fuzz_walk_frame_t;

static const int64_t g_jw_fuzz_i64[] = {
    0, 1, -1, 9, -9, INT64_MAX, INT64_MAX - 1, INT64_MIN, INT64_MIN + 1, INT32_MAX, INT32_MIN, 1000000000000
};

static const uint64_t g_jw_fuzz_u64[] = {
    0, 1, 9, 10, UINT64_C(4294967295), UINT64_C(4294967296), UINT64_C(9223372036854775808), UINT64_MAX - 1,
    UINT64_MAX
};

static char g_jw_fuzz_input[JW_FUZZ_INPUT_MAX];
static char g_jw_fuzz_storage[JW_FUZZ_GUARD_BYTES + JW_FUZZ_BUFFER_MAX + JW_FUZZ_GUARD_BYTES];
static unsigned char g_jw_fuzz_arena_memory[JW_FUZZ_ARENA_BYTES];
static jw_fuzz_reader_t g_jw_fuzz_reader;
static jw_fuzz_token_t g_jw_fuzz_tokens[JW_FUZZ_TOKENS_MAX];
static jw_fuzz_walk_frame_t g_jw_fuzz_walk[JSON_MAX_DEPTH + 2u];
static bool g_jw_fuzz_is_object[JSON_MAX_DEPTH];
static size_t g_jw_fuzz_object_start[JSON_MAX_DEPTH];
static core_arena_t g_jw_fuzz_arena;
static core_buf_t g_jw_fuzz_buffer;
static json_writer_t g_jw_fuzz_writer;
static size_t g_jw_fuzz_token_count;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void jw_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static uint32_t jw_fuzz_next_byte(jw_fuzz_reader_t *reader) {
    uint32_t value = 0;
    unsigned char byte;
    if (reader->cursor < reader->size) {
        byte = (unsigned char)reader->bytes[reader->cursor];
        value = byte;
        reader->cursor++;
    }
    return value;
}

static core_str_t jw_fuzz_next_slice(jw_fuzz_reader_t *reader) {
    uint32_t wanted = jw_fuzz_next_byte(reader);
    size_t span = (size_t)(wanted % (uint32_t)(JW_FUZZ_SLICE_MAX + 1u));
    size_t left = reader->size - reader->cursor;
    size_t length = span < left ? span : left;
    const char *start = reader->bytes + reader->cursor;
    reader->cursor += length;
    return (core_str_t){start, length};
}

static int64_t jw_fuzz_next_i64(jw_fuzz_reader_t *reader) {
    uint32_t pick = jw_fuzz_next_byte(reader);
    size_t count = sizeof g_jw_fuzz_i64 / sizeof g_jw_fuzz_i64[0];
    return g_jw_fuzz_i64[(size_t)(pick % (uint32_t)count)];
}

static uint64_t jw_fuzz_next_u64(jw_fuzz_reader_t *reader) {
    uint32_t pick = jw_fuzz_next_byte(reader);
    size_t count = sizeof g_jw_fuzz_u64 / sizeof g_jw_fuzz_u64[0];
    return g_jw_fuzz_u64[(size_t)(pick % (uint32_t)count)];
}

static jw_fuzz_token_t *jw_fuzz_new_token(jw_fuzz_token_kind_t kind) {
    jw_fuzz_token_t *token;
    jw_fuzz_require(g_jw_fuzz_token_count < JW_FUZZ_TOKENS_MAX);
    token = &g_jw_fuzz_tokens[g_jw_fuzz_token_count];
    g_jw_fuzz_token_count++;
    token->kind = kind;
    token->depth = 0;
    return token;
}

static bool jw_fuzz_key_was_used(core_str_t key, size_t depth) {
    size_t index;
    size_t top = depth - 1u;
    for (index = g_jw_fuzz_object_start[top]; index < g_jw_fuzz_token_count; index++) {
        const jw_fuzz_token_t *token = &g_jw_fuzz_tokens[index];
        if (token->kind == JW_FUZZ_TOKEN_KEY && token->depth == depth &&
            core_str_eq(token->text, key)) {
            return true;
        }
    }
    return false;
}

static void jw_fuzz_note_container(bool is_object) {
    size_t parent = g_jw_fuzz_writer.depth;
    if (parent < JSON_MAX_DEPTH) {
        g_jw_fuzz_is_object[parent] = is_object;
        g_jw_fuzz_object_start[parent] = g_jw_fuzz_token_count;
    }
}

static void jw_fuzz_do_begin_object(void) {
    jw_fuzz_token_t *token = jw_fuzz_new_token(JW_FUZZ_TOKEN_OBJECT_BEGIN);
    token->depth = g_jw_fuzz_writer.depth;
    jw_fuzz_note_container(true);
    json_w_begin_object(&g_jw_fuzz_writer);
}

static void jw_fuzz_do_end_object(void) {
    jw_fuzz_token_t *token = jw_fuzz_new_token(JW_FUZZ_TOKEN_OBJECT_END);
    token->depth = g_jw_fuzz_writer.depth;
    json_w_end_object(&g_jw_fuzz_writer);
}

static void jw_fuzz_do_begin_array(void) {
    jw_fuzz_token_t *token = jw_fuzz_new_token(JW_FUZZ_TOKEN_ARRAY_BEGIN);
    token->depth = g_jw_fuzz_writer.depth;
    jw_fuzz_note_container(false);
    json_w_begin_array(&g_jw_fuzz_writer);
}

static void jw_fuzz_do_end_array(void) {
    jw_fuzz_token_t *token = jw_fuzz_new_token(JW_FUZZ_TOKEN_ARRAY_END);
    token->depth = g_jw_fuzz_writer.depth;
    json_w_end_array(&g_jw_fuzz_writer);
}

static void jw_fuzz_do_key(void) {
    core_str_t key = jw_fuzz_next_slice(&g_jw_fuzz_reader);
    size_t depth = g_jw_fuzz_writer.depth;
    jw_fuzz_token_t *token;
    if (json_w_ok(&g_jw_fuzz_writer) && depth > 0u && g_jw_fuzz_is_object[depth - 1u] &&
        jw_fuzz_key_was_used(key, depth)) {
        return;
    }
    token = jw_fuzz_new_token(JW_FUZZ_TOKEN_KEY);
    token->text = key;
    token->depth = depth;
    json_w_key(&g_jw_fuzz_writer, key);
}

static void jw_fuzz_do_string(void) {
    core_str_t text = jw_fuzz_next_slice(&g_jw_fuzz_reader);
    jw_fuzz_token_t *token = jw_fuzz_new_token(JW_FUZZ_TOKEN_STRING);
    token->text = text;
    token->depth = g_jw_fuzz_writer.depth;
    json_w_string(&g_jw_fuzz_writer, text);
}

static void jw_fuzz_do_i64(void) {
    int64_t value = jw_fuzz_next_i64(&g_jw_fuzz_reader);
    jw_fuzz_token_t *token = jw_fuzz_new_token(JW_FUZZ_TOKEN_I64);
    token->signed_value = value;
    json_w_i64(&g_jw_fuzz_writer, value);
}

static void jw_fuzz_do_u64(void) {
    uint64_t value = jw_fuzz_next_u64(&g_jw_fuzz_reader);
    jw_fuzz_token_t *token = jw_fuzz_new_token(JW_FUZZ_TOKEN_U64);
    token->unsigned_value = value;
    json_w_u64(&g_jw_fuzz_writer, value);
}

static void jw_fuzz_do_bool(void) {
    uint32_t pick = jw_fuzz_next_byte(&g_jw_fuzz_reader);
    bool value = (pick & 1u) != 0u;
    jw_fuzz_token_t *token = jw_fuzz_new_token(JW_FUZZ_TOKEN_BOOL);
    token->bool_value = value;
    json_w_bool(&g_jw_fuzz_writer, value);
}

static void jw_fuzz_do_null(void) {
    jw_fuzz_token_t *token = jw_fuzz_new_token(JW_FUZZ_TOKEN_NULL);
    token->depth = g_jw_fuzz_writer.depth;
    json_w_null(&g_jw_fuzz_writer);
}

static void jw_fuzz_step_structure(uint32_t operation) {
    switch (operation) {
    case JW_FUZZ_OP_OBJECT_BEGIN:
        jw_fuzz_do_begin_object();
        break;
    case JW_FUZZ_OP_OBJECT_END:
        jw_fuzz_do_end_object();
        break;
    case JW_FUZZ_OP_ARRAY_BEGIN:
        jw_fuzz_do_begin_array();
        break;
    case JW_FUZZ_OP_ARRAY_END:
        jw_fuzz_do_end_array();
        break;
    }
}

static void jw_fuzz_step_value(uint32_t operation) {
    switch (operation) {
    case JW_FUZZ_OP_KEY:
        jw_fuzz_do_key();
        break;
    case JW_FUZZ_OP_STRING:
        jw_fuzz_do_string();
        break;
    case JW_FUZZ_OP_I64:
        jw_fuzz_do_i64();
        break;
    case JW_FUZZ_OP_U64:
        jw_fuzz_do_u64();
        break;
    case JW_FUZZ_OP_BOOL:
        jw_fuzz_do_bool();
        break;
    case JW_FUZZ_OP_NULL:
        jw_fuzz_do_null();
        break;
    }
}

static void jw_fuzz_step(void) {
    uint32_t code = jw_fuzz_next_byte(&g_jw_fuzz_reader);
    uint32_t operation = code % (uint32_t)JW_FUZZ_OP_COUNT;
    if (operation < (uint32_t)JW_FUZZ_OP_KEY) {
        jw_fuzz_step_structure(operation);
    } else {
        jw_fuzz_step_value(operation);
    }
}

static void jw_fuzz_execute(size_t capacity) {
    size_t step;
    memset(g_jw_fuzz_storage, JW_FUZZ_GUARD, sizeof g_jw_fuzz_storage);
    jw_fuzz_require(core_buf_init(&g_jw_fuzz_buffer, g_jw_fuzz_storage + JW_FUZZ_GUARD_BYTES, capacity));
    jw_fuzz_require(json_w_init(&g_jw_fuzz_writer, &g_jw_fuzz_buffer));
    g_jw_fuzz_token_count = 0;
    g_jw_fuzz_reader.cursor = JW_FUZZ_CAPACITY_BYTES;
    for (step = 0; step < JW_FUZZ_STEPS_MAX; step++) {
        if (g_jw_fuzz_reader.cursor >= g_jw_fuzz_reader.size) {
            break;
        }
        jw_fuzz_step();
    }
}

static void jw_fuzz_check_canaries(size_t capacity) {
    size_t index;
    for (index = 0; index < JW_FUZZ_GUARD_BYTES; index++) {
        jw_fuzz_require((unsigned char)g_jw_fuzz_storage[index] == JW_FUZZ_GUARD);
    }
    for (index = JW_FUZZ_GUARD_BYTES + capacity; index < sizeof g_jw_fuzz_storage; index++) {
        jw_fuzz_require((unsigned char)g_jw_fuzz_storage[index] == JW_FUZZ_GUARD);
    }
    jw_fuzz_require(core_buf_len(&g_jw_fuzz_buffer) <= capacity);
}

static json_err_t jw_fuzz_parse(core_str_t text, const json_value_t **root) {
    size_t offset = 0;
    json_err_t code;
    jw_fuzz_require(core_arena_init(&g_jw_fuzz_arena, g_jw_fuzz_arena_memory, sizeof g_jw_fuzz_arena_memory));
    code = json_parse(&g_jw_fuzz_arena, text, NULL, (json_output_t){root, &offset});
    if (code == JSON_OK) {
        jw_fuzz_require(offset == 0 && *root != NULL);
    }
    return code;
}

static void jw_fuzz_check_string(const json_value_t *node, core_str_t expected) {
    core_str_t text = {NULL, 0};
    jw_fuzz_require(json_type(node) == JSON_STRING);
    jw_fuzz_require(json_get_str(node, &text));
    jw_fuzz_require(core_str_eq(text, expected));
}

static void jw_fuzz_check_i64(const json_value_t *node, int64_t expected) {
    int64_t value = 0;
    jw_fuzz_require(json_type(node) == JSON_NUMBER);
    jw_fuzz_require(json_get_i64(node, &value));
    jw_fuzz_require(value == expected);
}

static void jw_fuzz_check_u64(const json_value_t *node, uint64_t expected) {
    uint64_t value = 0;
    jw_fuzz_require(json_type(node) == JSON_NUMBER);
    jw_fuzz_require(json_get_u64(node, &value));
    jw_fuzz_require(value == expected);
}

static void jw_fuzz_check_bool(const json_value_t *node, bool expected) {
    bool value = false;
    jw_fuzz_require(json_type(node) == JSON_BOOL);
    jw_fuzz_require(json_get_bool(node, &value));
    jw_fuzz_require(value == expected);
}

static void jw_fuzz_check_scalar(const json_value_t *node, const jw_fuzz_token_t *token) {
    switch ((uint32_t)token->kind) {
    case JW_FUZZ_TOKEN_STRING:
        jw_fuzz_check_string(node, token->text);
        break;
    case JW_FUZZ_TOKEN_I64:
        jw_fuzz_check_i64(node, token->signed_value);
        break;
    case JW_FUZZ_TOKEN_U64:
        jw_fuzz_check_u64(node, token->unsigned_value);
        break;
    case JW_FUZZ_TOKEN_BOOL:
        jw_fuzz_check_bool(node, token->bool_value);
        break;
    case JW_FUZZ_TOKEN_NULL:
        jw_fuzz_require(json_type(node) == JSON_NULL);
        break;
    default:
        jw_fuzz_require(false);
        break;
    }
}

static bool jw_fuzz_begin_container(const json_value_t *node, const jw_fuzz_token_t *token,
                                    jw_fuzz_walk_frame_t *frame) {
    if (token->kind == JW_FUZZ_TOKEN_OBJECT_BEGIN) {
        jw_fuzz_require(json_type(node) == JSON_OBJECT);
        frame->node = node;
        frame->next_child = 0;
        frame->is_object = true;
        return true;
    }
    if (token->kind == JW_FUZZ_TOKEN_ARRAY_BEGIN) {
        jw_fuzz_require(json_type(node) == JSON_ARRAY);
        frame->node = node;
        frame->next_child = 0;
        frame->is_object = false;
        return true;
    }
    return false;
}

static void jw_fuzz_check_value(const json_value_t *node, size_t *token_index, size_t *depth) {
    const jw_fuzz_token_t *token;
    jw_fuzz_require(*token_index < g_jw_fuzz_token_count);
    token = &g_jw_fuzz_tokens[*token_index];
    *token_index = *token_index + 1u;
    jw_fuzz_require(*depth < JSON_MAX_DEPTH + 1u);
    if (jw_fuzz_begin_container(node, token, &g_jw_fuzz_walk[*depth])) {
        *depth = *depth + 1u;
        return;
    }
    jw_fuzz_check_scalar(node, token);
}

static void jw_fuzz_check_end(jw_fuzz_walk_frame_t *frame, size_t *token_index, size_t *depth) {
    jw_fuzz_token_kind_t wanted =
        frame->is_object ? JW_FUZZ_TOKEN_OBJECT_END : JW_FUZZ_TOKEN_ARRAY_END;
    jw_fuzz_require(*token_index < g_jw_fuzz_token_count);
    jw_fuzz_require(g_jw_fuzz_tokens[*token_index].kind == wanted);
    *token_index = *token_index + 1u;
    *depth = *depth - 1u;
}

static void jw_fuzz_check_child(jw_fuzz_walk_frame_t *frame, size_t *token_index, size_t *depth) {
    size_t child_index = frame->next_child;
    const json_value_t *child = json_at(frame->node, child_index);
    frame->next_child = child_index + 1u;
    if (frame->is_object) {
        const jw_fuzz_token_t *token;
        jw_fuzz_require(*token_index < g_jw_fuzz_token_count);
        token = &g_jw_fuzz_tokens[*token_index];
        jw_fuzz_require(token->kind == JW_FUZZ_TOKEN_KEY);
        jw_fuzz_require(core_str_eq(token->text, json_key_at(frame->node, child_index)));
        *token_index = *token_index + 1u;
    }
    jw_fuzz_check_value(child, token_index, depth);
}

static void jw_fuzz_check_tree(const json_value_t *root) {
    size_t token_index = 0;
    size_t depth = 0;
    jw_fuzz_check_value(root, &token_index, &depth);
    while (depth > 0) {
        jw_fuzz_walk_frame_t *frame = &g_jw_fuzz_walk[depth - 1u];
        if (frame->next_child >= json_len(frame->node)) {
            jw_fuzz_check_end(frame, &token_index, &depth);
        } else {
            jw_fuzz_check_child(frame, &token_index, &depth);
        }
    }
    jw_fuzz_require(token_index == g_jw_fuzz_token_count);
}

static void jw_fuzz_check_document(void) {
    const json_value_t *root = NULL;
    json_err_t code;
    if (!json_w_ok(&g_jw_fuzz_writer)) {
        return;
    }
    code = jw_fuzz_parse(core_buf_str(&g_jw_fuzz_buffer), &root);
    if (!json_w_done(&g_jw_fuzz_writer)) {
        jw_fuzz_require(code != JSON_OK);
        return;
    }
    jw_fuzz_require(code == JSON_OK && root != NULL);
    jw_fuzz_check_tree(root);
}

static void jw_fuzz_check_tight_capacity(size_t required_length) {
    jw_fuzz_execute(required_length);
    jw_fuzz_require(!json_w_ok(&g_jw_fuzz_writer));
    jw_fuzz_require(!json_w_done(&g_jw_fuzz_writer));
    jw_fuzz_require(core_buf_overflow(&g_jw_fuzz_buffer));
    jw_fuzz_check_canaries(required_length);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t take = size < sizeof g_jw_fuzz_input ? size : sizeof g_jw_fuzz_input;
    uint32_t raw;
    size_t capacity;
    size_t required_length;
    if (take > 0u) {
        memcpy(g_jw_fuzz_input, data, take);
    }
    g_jw_fuzz_reader.bytes = g_jw_fuzz_input;
    g_jw_fuzz_reader.size = take;
    g_jw_fuzz_reader.cursor = 0;
    raw = jw_fuzz_next_byte(&g_jw_fuzz_reader);
    raw = (raw << 8u) | jw_fuzz_next_byte(&g_jw_fuzz_reader);
    capacity = (size_t)(raw % (uint32_t)(JW_FUZZ_BUFFER_MAX + 1u));
    jw_fuzz_execute(capacity);
    jw_fuzz_check_canaries(capacity);
    jw_fuzz_check_document();
    if (json_w_done(&g_jw_fuzz_writer)) {
        required_length = core_buf_len(&g_jw_fuzz_buffer);
        jw_fuzz_check_tight_capacity(required_length);
    }
    return 0;
}
