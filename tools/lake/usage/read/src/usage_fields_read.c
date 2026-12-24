#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/lake/usage/read/usage_read.h"

enum { USAGE_PATH_LOST = UINT16_MAX };

static void take_key(usage_fields_work *work, const jpull_tok_t *token) {
    uint32_t start = work->lengths[work->depth];
    uint32_t dot = start == 0 ? 0u : 1u;
    work->length = USAGE_PATH_LOST;
    if (start == USAGE_PATH_LOST || token->text.len == 0) return;
    if (memchr(token->text.ptr, '.', token->text.len) != NULL) return;
    if (start + dot + token->text.len > USAGE_PATH_BYTES) return;
    if (dot != 0) work->path[start] = '.';
    memcpy(work->path + start + dot, token->text.ptr, token->text.len);
    work->length = start + dot + (uint32_t)token->text.len;
}

static void enter(usage_fields_work *work, bool object) {
    if (!object) work->length = USAGE_PATH_LOST;
    work->depth++;
    work->lengths[work->depth] = work->length;
}

static void leave(usage_fields_work *work) {
    work->depth--;
    work->length = work->lengths[work->depth];
}

static usage_field *field_here(const usage_fields_work *work, const usage_field_table *table) {
    core_str_t path = {work->path, work->length};
    uint32_t index;
    if (work->length == 0 || work->length == USAGE_PATH_LOST) return NULL;
    for (index = 0; index < table->count; index++) {
        if (core_str_eq(path, core_str_from_cstr(table->paths[index]))) return &table->fields[index];
    }
    return NULL;
}

static bool text_fits(const jpull_tok_t *token) {
    size_t index;
    if (token->overlong || token->text.len > USAGE_TEXT_BYTES) return false;
    for (index = 0; index < token->text.len; index++) {
        if (token->text.ptr[index] < 0x20 || token->text.ptr[index] > 0x7e) return false;
    }
    return true;
}

static void put_text(usage_field *field, const jpull_tok_t *token, usage_field_kind kind) {
    field->kind = USAGE_FIELD_OTHER;
    if (!text_fits(token)) return;
    field->kind = kind;
    if (token->text.len > 0) memcpy(field->text, token->text.ptr, token->text.len);
}

static bool take_value(const usage_fields_work *work, const jpull_tok_t *token, const usage_field_table *table) {
    usage_field *field = field_here(work, table);
    if (field == NULL) return true;
    if (field->kind != USAGE_FIELD_MISSING) return false;
    field->kind = USAGE_FIELD_OTHER;
    if (token->kind == JP_NULL) field->kind = USAGE_FIELD_NULL;
    if (token->kind == JP_BEGIN_OBJ) field->kind = USAGE_FIELD_OBJECT;
    if (token->kind == JP_STRING) put_text(field, token, USAGE_FIELD_TEXT);
    if (token->kind == JP_NUMBER) put_text(field, token, USAGE_FIELD_NUMBER);
    return true;
}

static bool take_token(usage_fields_work *work, const jpull_tok_t *token, const usage_field_table *table) {
    if (token->kind == JP_KEY) {
        take_key(work, token);
        return true;
    }
    if (token->kind == JP_END_OBJ || token->kind == JP_END_ARR) {
        leave(work);
        return true;
    }
    if (!take_value(work, token, table)) return false;
    if (token->kind == JP_BEGIN_OBJ || token->kind == JP_BEGIN_ARR) enter(work, token->kind == JP_BEGIN_OBJ);
    return true;
}

static bool start_work(usage_fields_work *work, core_str_t line) {
    jpull_limits_t limits = jpull_limits_default();
    limits.max_depth = JPULL_DEPTH_CAP;
    limits.skip_overlong = true;
    memset(work, 0, sizeof *work);
    return jpull_init(&work->parser, work->scratch, sizeof work->scratch, &limits) &&
           jpull_feed(&work->parser, line, true);
}

static bool take_line(usage_fields_work *work, const usage_field_table *table) {
    jpull_tok_t token;
    jpull_kind_t kind;
    for (kind = jpull_next(&work->parser, &token); kind != JP_END; kind = jpull_next(&work->parser, &token)) {
        if (kind == JP_ERROR || kind == JP_NEED_MORE) return false;
        if (!take_token(work, &token, table)) return false;
    }
    return true;
}

bool usage_fields_read(usage_fields_work *work, core_str_t line, const usage_field_table *table) {
    bool whole;
    memset(table->fields, 0, table->count * sizeof table->fields[0]);
    whole = start_work(work, line) && take_line(work, table);
    memset(work, 0, sizeof *work);
    if (!whole) memset(table->fields, 0, table->count * sizeof table->fields[0]);
    return whole;
}
