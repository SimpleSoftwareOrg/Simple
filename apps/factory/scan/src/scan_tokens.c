#include <stdbool.h>
#include <stddef.h>

#include "apps/factory/scan/scan.h"

enum { SCAN_ACCESS_NEED = 16, SCAN_REFRESH_NEED = 24, SCAN_REFRESH_SLASH = 2 };

typedef struct scan_renew_state {
    const char *prefix;
    size_t prefix_len;
    size_t need;
    size_t matched;
    size_t body;
    unsigned char prev;
    bool allow_dot;
} scan_renew_state;

static bool scan_is_refresh_char(unsigned char byte) {
    bool upper = byte >= 'A' && byte <= 'Z';
    bool lower = byte >= 'a' && byte <= 'z';
    bool digit = byte >= '0' && byte <= '9';
    return upper || lower || digit || byte == '-' || byte == '_';
}

static bool scan_is_access_char(unsigned char byte) {
    return scan_is_refresh_char(byte) || byte == '.';
}

static bool scan_skip_byte(const unsigned char *bytes, size_t spot, bool marks) {
    unsigned char byte = bytes[spot];
    if (byte == ' ' || byte == '\t' || byte == '\r' || byte == '\n') return true;
    return marks && spot > 0u && bytes[spot - 1u] == '\n' && (byte == '+' || byte == '-');
}

static size_t scan_renew_break(const scan_renew_state *state, unsigned char byte) {
    if (!state->allow_dot && byte == '/' && state->prev == '1') return SCAN_REFRESH_SLASH;
    return byte == (unsigned char)state->prefix[0] ? 1u : 0u;
}

static size_t scan_renew_prefix(const scan_renew_state *state, unsigned char byte) {
    if (byte == (unsigned char)state->prefix[state->matched]) return state->matched + 1u;
    return byte == (unsigned char)state->prefix[0] ? 1u : 0u;
}

static bool scan_renew_step(scan_renew_state *state, unsigned char byte) {
    bool valid = state->allow_dot ? scan_is_access_char(byte) : scan_is_refresh_char(byte);
    bool hit = false;
    if (state->matched == state->prefix_len) {
        if (valid) {
            state->body++;
            hit = state->body >= state->need;
        } else {
            state->matched = scan_renew_break(state, byte);
            state->body = 0u;
        }
    } else {
        state->matched = scan_renew_prefix(state, byte);
    }
    state->prev = byte;
    return hit;
}

static bool scan_renew_pass(const unsigned char *bytes, size_t len, bool marks) {
    scan_renew_state access = {.prefix = "ya29.", .prefix_len = 5u, .need = SCAN_ACCESS_NEED, .allow_dot = true};
    scan_renew_state refresh = {.prefix = "1//0", .prefix_len = 4u, .need = SCAN_REFRESH_NEED, .allow_dot = false};
    for (size_t idx = 0; idx < len; idx++) {
        if (scan_skip_byte(bytes, idx, marks)) continue;
        if (scan_renew_step(&access, bytes[idx]) || scan_renew_step(&refresh, bytes[idx])) return true;
    }
    return false;
}

static bool scan_tokens_renewed(const unsigned char *bytes, size_t len) {
    return scan_renew_pass(bytes, len, false) || scan_renew_pass(bytes, len, true);
}

bool scan_tokens_hold(const scan_tokens *tokens, const unsigned char *bytes, size_t len) {
    if (tokens == NULL || bytes == NULL || tokens->count > SCAN_TOKENS_MAX) return false;
    for (size_t idx = 0; idx < tokens->count; idx++) {
        if (scan_holds(&tokens->items[idx], bytes, len)) return true;
    }
    return scan_tokens_renewed(bytes, len);
}
