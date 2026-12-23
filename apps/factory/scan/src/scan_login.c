#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/scan/scan_login.h"

enum { SCAN_TOKEN_FIRST_BYTE = 0x21, SCAN_TOKEN_LAST_BYTE = 0x7e };

typedef enum { SCAN_LOGIN_NONE = 0, SCAN_LOGIN_ACCESS, SCAN_LOGIN_REFRESH, SCAN_LOGIN_ID } scan_login_field;

typedef struct scan_login_parse {
    scan_login_field wanted;
    scan_tokens *tokens;
    uint8_t fault;
} scan_login_parse;

static bool scan_login_eq(core_str_t text, const char *word) {
    size_t len = strlen(word);
    return text.len == len && memcmp(text.ptr, word, len) == 0;
}

static scan_login_field scan_login_kind(core_str_t name) {
    if (scan_login_eq(name, "access_token") || scan_login_eq(name, "accessToken")) return SCAN_LOGIN_ACCESS;
    if (scan_login_eq(name, "refresh_token") || scan_login_eq(name, "refreshToken")) return SCAN_LOGIN_REFRESH;
    if (scan_login_eq(name, "id_token") || scan_login_eq(name, "idToken")) return SCAN_LOGIN_ID;
    return SCAN_LOGIN_NONE;
}

static bool scan_login_printable(const unsigned char *bytes, size_t len) {
    for (size_t idx = 0; idx < len; idx++) {
        if (bytes[idx] < SCAN_TOKEN_FIRST_BYTE || bytes[idx] > SCAN_TOKEN_LAST_BYTE) return false;
    }
    return true;
}

static bool scan_login_same(const scan_tokens *tokens, const unsigned char *bytes, size_t len) {
    for (size_t idx = 0; idx < tokens->count; idx++) {
        const scan_key *item = &tokens->items[idx];
        if (item->len == len && memcmp(item->bytes, bytes, len) == 0) return true;
    }
    return false;
}

static bool scan_login_append(scan_tokens *tokens, const unsigned char *bytes, size_t len) {
    if (scan_login_same(tokens, bytes, len)) return true;
    if (tokens->count >= SCAN_TOKENS_MAX) return false;
    memcpy(tokens->items[tokens->count].bytes, bytes, len);
    tokens->items[tokens->count].len = len;
    tokens->count++;
    return true;
}

static bool scan_login_store(scan_login_parse *state, core_str_t raw) {
    const unsigned char *bytes = (const unsigned char *)raw.ptr;
    size_t len = raw.len;
    state->fault = SCAN_LOGIN_BAD_TOKEN;
    if (len < SCAN_TOKEN_MIN || len > SCAN_TOKEN_MAX || !scan_login_printable(bytes, len)) return false;
    if (state->wanted == SCAN_LOGIN_ID) {
        const unsigned char *dot = memchr(bytes, '.', len);
        if (dot != NULL) {
            len = len - (size_t)(dot - bytes) - 1u;
            bytes = dot + 1u;
            if (len == 0u) return false;
        }
    }
    if (state->wanted == SCAN_LOGIN_REFRESH) state->tokens->has_refresh = true;
    state->fault = SCAN_LOGIN_TOO_MANY;
    return scan_login_append(state->tokens, bytes, len);
}

static bool scan_login_step(scan_login_parse *state, const jpull_tok_t *token) {
    if (token->kind == JP_KEY) {
        state->wanted = token->overlong ? SCAN_LOGIN_NONE : scan_login_kind(token->text);
        return true;
    }
    if (token->kind == JP_STRING && state->wanted != SCAN_LOGIN_NONE) {
        bool stored = scan_login_store(state, token->overlong ? (core_str_t){NULL, 0u} : token->text);
        state->wanted = SCAN_LOGIN_NONE;
        return stored;
    }
    state->wanted = SCAN_LOGIN_NONE;
    return true;
}

static bool scan_login_open(const unsigned char *file, size_t len, scan_login_room *room) {
    jpull_limits_t lim = {.max_depth = SCAN_LOGIN_DEPTH, .max_string = SIZE_MAX, .skip_overlong = true};
    if (!jpull_init(&room->parser, room->scratch, sizeof room->scratch, &lim)) return false;
    return jpull_feed(&room->parser, (core_str_t){(const char *)file, len}, true);
}

static uint8_t scan_login_walk(const unsigned char *file, size_t len, scan_login_room *room, scan_tokens *tokens) {
    scan_login_parse state = {.wanted = SCAN_LOGIN_NONE, .tokens = tokens};
    jpull_tok_t token;
    if (!scan_login_open(file, len, room)) return SCAN_LOGIN_NO_JSON;
    for (size_t step = 0; step <= len + 1u; step++) {
        jpull_kind_t kind = jpull_next(&room->parser, &token);
        if (kind == JP_END) return tokens->has_refresh ? SCAN_LOGIN_GOOD : SCAN_LOGIN_NO_REFRESH;
        if (kind == JP_ERROR || kind == JP_NEED_MORE) return SCAN_LOGIN_NO_JSON;
        if (!scan_login_step(&state, &token)) return state.fault;
    }
    return SCAN_LOGIN_NO_JSON;
}

static uint8_t scan_login_fault(const unsigned char *file, size_t len, scan_login_room *room, scan_tokens *tokens) {
    if (file == NULL) return SCAN_LOGIN_NO_FILE;
    if (len > SCAN_LOGIN_FILE_MAX) return SCAN_LOGIN_TOO_LONG;
    return len == 0u ? SCAN_LOGIN_NO_JSON : scan_login_walk(file, len, room, tokens);
}

bool scan_login_take(const unsigned char *file, size_t len, scan_login_room *room, scan_tokens *tokens) {
    if (tokens == NULL) return false;
    memset(tokens, 0, sizeof *tokens);
    if (room == NULL) return false;
    room->fault = scan_login_fault(file, len, room, tokens);
    if (room->fault == SCAN_LOGIN_GOOD) return true;
    memset(tokens, 0, sizeof *tokens);
    return false;
}
