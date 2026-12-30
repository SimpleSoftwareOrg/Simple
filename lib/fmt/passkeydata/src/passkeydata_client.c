#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/claims/claims.h"
#include "lib/fmt/jpull/jpull.h"
#include "lib/fmt/passkeydata/passkeydata.h"

typedef enum { FIELD_TYPE = 0, FIELD_CHALLENGE, FIELD_ORIGIN, FIELD_CROSS_ORIGIN, FIELD_TOP_ORIGIN, FIELD_NONE } field;

enum { FIELDS_NEEDED = 1 << FIELD_TYPE | 1 << FIELD_CHALLENGE | 1 << FIELD_ORIGIN, PIECE_SIGNS = 64, PIECE_BYTES = 48 };

typedef struct client_scan {
    core_buf_t kept;
    passkeydata_client *client;
    size_t depth;
    uint32_t seen;
    field waiting;
} client_scan;

static const char *const field_names[FIELD_NONE] = {"type", "challenge", "origin", "crossOrigin", "topOrigin"};

static field field_of(core_str_t key) {
    for (field at = FIELD_TYPE; at < FIELD_NONE; at++) {
        if (core_str_eq(key, core_str_from_cstr(field_names[at]))) {
            return at;
        }
    }
    return FIELD_NONE;
}

__attribute__((noinline)) static passkeydata_code base64url_ok(core_str_t text) {
    uint8_t piece[PIECE_BYTES];
    for (size_t at = 0; at < text.len; at += PIECE_SIGNS) {
        size_t left = text.len - at;
        size_t written;
        core_str_t signs = {text.ptr + at, left < PIECE_SIGNS ? left : PIECE_SIGNS};
        if (claims_decode(signs, piece, sizeof piece, &written) != CLAIMS_OK) {
            return PASSKEYDATA_E_BASE64;
        }
    }
    return PASSKEYDATA_OK;
}

static core_str_t keep(core_buf_t *kept, core_str_t decoded) {
    size_t before = core_buf_len(kept);
    core_buf_put_str(kept, decoded);
    return (core_str_t){core_buf_cstr(kept) + before, core_buf_len(kept) - before};
}

static passkeydata_code note_value(client_scan *scan, const jpull_tok_t *token) {
    core_str_t *const views[FIELD_NONE] = {&scan->client->type, &scan->client->challenge, &scan->client->origin, NULL,
                                           &scan->client->top_origin};
    field waiting = scan->waiting;
    scan->waiting = FIELD_NONE;
    if (waiting == FIELD_CROSS_ORIGIN) {
        scan->client->cross_origin = token->kind == JP_TRUE;
        return token->kind == JP_TRUE || token->kind == JP_FALSE ? PASSKEYDATA_OK : PASSKEYDATA_E_VALUE;
    }
    if (token->kind != JP_STRING) {
        return PASSKEYDATA_E_VALUE;
    }
    *views[waiting] = keep(&scan->kept, token->text);
    return waiting == FIELD_CHALLENGE ? base64url_ok(scan->client->challenge) : PASSKEYDATA_OK;
}

static passkeydata_code note_key(client_scan *scan, core_str_t key) {
    uint32_t bit;
    scan->waiting = scan->depth == 1 ? field_of(key) : FIELD_NONE;
    if (scan->waiting == FIELD_NONE) {
        return PASSKEYDATA_OK;
    }
    bit = 1u << scan->waiting;
    if ((scan->seen & bit) != 0) {
        return PASSKEYDATA_E_TWICE;
    }
    scan->seen |= bit;
    return PASSKEYDATA_OK;
}

static passkeydata_code note_token(client_scan *scan, const jpull_tok_t *token) {
    if (scan->depth == 0 && token->kind != JP_BEGIN_OBJ) {
        return PASSKEYDATA_E_JSON;
    }
    if (token->kind == JP_KEY) {
        return note_key(scan, token->text);
    }
    if (scan->waiting != FIELD_NONE) {
        return note_value(scan, token);
    }
    if (token->kind == JP_BEGIN_OBJ || token->kind == JP_BEGIN_ARR) {
        scan->depth++;
    } else if (token->kind == JP_END_OBJ || token->kind == JP_END_ARR) {
        scan->depth--;
    }
    return PASSKEYDATA_OK;
}

static passkeydata_code read_all(client_scan *scan, core_str_t text, char *scratch) {
    jpull_t parser;
    jpull_tok_t token;
    passkeydata_code code = PASSKEYDATA_OK;
    if (!core_buf_init(&scan->kept, scratch + PASSKEYDATA_CLIENT_MAX_BYTES, PASSKEYDATA_CLIENT_MAX_BYTES) ||
        !jpull_init(&parser, scratch, PASSKEYDATA_CLIENT_MAX_BYTES, NULL) || !jpull_feed(&parser, text, true)) {
        return PASSKEYDATA_E_ARG;
    }
    while (code == PASSKEYDATA_OK && jpull_next(&parser, &token) != JP_END) {
        code = token.kind == JP_ERROR ? PASSKEYDATA_E_JSON : note_token(scan, &token);
    }
    if (code != PASSKEYDATA_OK) {
        return code;
    }
    return (scan->seen & FIELDS_NEEDED) == FIELDS_NEEDED ? PASSKEYDATA_OK : PASSKEYDATA_E_MISSING;
}

passkeydata_code passkeydata_client_read(core_str_t text, void *scratch, size_t scratch_size,
                                         passkeydata_client *client) {
    client_scan scan = {.client = client, .waiting = FIELD_NONE};
    passkeydata_code code;
    if (client == NULL) {
        return PASSKEYDATA_E_ARG;
    }
    *client = (passkeydata_client){0};
    if (text.ptr == NULL || scratch == NULL || scratch_size < PASSKEYDATA_SCRATCH_BYTES) {
        return PASSKEYDATA_E_ARG;
    }
    code = text.len > PASSKEYDATA_CLIENT_MAX_BYTES ? PASSKEYDATA_E_SIZE : read_all(&scan, text, scratch);
    if (code != PASSKEYDATA_OK) {
        *client = (passkeydata_client){0};
    }
    return code;
}
