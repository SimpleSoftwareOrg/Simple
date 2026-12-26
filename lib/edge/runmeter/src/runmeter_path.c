#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/edge/runmeter/src/runmeter_inner.h"

void runmeter_path_begin(runmeter *meter) {
    meter->depth = 0;
    meter->open = 0;
    meter->path_len = 0;
    meter->named = true;
    meter->twice = false;
    memset(meter->values, 0, sizeof meter->values);
}

static bool path_seen(const runmeter *meter) {
    return meter->named && meter->depth == meter->open;
}

static bool path_key_plain(const jpull_tok_t *key) {
    return key->text.len > 0u && memchr(key->text.ptr, '.', key->text.len) == NULL;
}

static void path_key(runmeter *meter, const jpull_tok_t *key) {
    size_t used;
    if (meter->depth != meter->open) return;
    used = meter->level_end[meter->open - 1u];
    meter->named = path_key_plain(key) && key->text.len < RUNMETER_PATH_MAX - used;
    if (!meter->named) return;
    if (used > 0u) {
        meter->path[used] = '.';
        used++;
    }
    memcpy(meter->path + used, key->text.ptr, key->text.len);
    meter->path_len = used + key->text.len;
}

static void path_open(runmeter *meter, bool object) {
    if (object && path_seen(meter) && meter->open < RUNMETER_LEVELS) {
        meter->level_end[meter->open] = meter->path_len;
        meter->open++;
    }
    meter->depth++;
}

static void path_close(runmeter *meter) {
    meter->depth--;
    if (meter->open > meter->depth) meter->open = meter->depth;
}

static void path_store(runmeter_value *slot, const jpull_tok_t *token) {
    bool kept = token->kind == JP_STRING || token->kind == JP_NUMBER;
    slot->kind = RUNMETER_OTHER;
    if (!kept || token->overlong || token->text.len > RUNMETER_VALUE_MAX) return;
    slot->kind = token->kind == JP_STRING ? RUNMETER_TEXT : RUNMETER_NUMBER;
    slot->len = token->text.len;
    if (token->text.len > 0u) memcpy(slot->bytes, token->text.ptr, token->text.len);
}

static void path_value(runmeter *meter, const jpull_tok_t *token) {
    core_str_t path = {meter->path, meter->path_len};
    if (!path_seen(meter)) return;
    for (uint32_t place = 0; place < RUNMETER_PLACES; place++) {
        const char *wanted = meter->form->paths[place];
        if (wanted == NULL || !core_str_eq(path, core_str_from_cstr(wanted))) continue;
        if (meter->values[place].kind != RUNMETER_ABSENT) {
            meter->twice = true;
            return;
        }
        path_store(&meter->values[place], token);
        return;
    }
}

void runmeter_path_token(runmeter *meter, const jpull_tok_t *token) {
    switch (token->kind) {
    case JP_KEY:
        path_key(meter, token);
        break;
    case JP_BEGIN_OBJ:
    case JP_BEGIN_ARR:
        path_value(meter, token);
        path_open(meter, token->kind == JP_BEGIN_OBJ);
        break;
    case JP_END_OBJ:
    case JP_END_ARR:
        path_close(meter);
        break;
    default:
        path_value(meter, token);
        break;
    }
}
