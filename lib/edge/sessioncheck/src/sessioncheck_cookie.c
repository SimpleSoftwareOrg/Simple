#include "lib/edge/sessioncheck/src/sessioncheck_internal.h"
#include "lib/fmt/claims/claims.h"

static const char cookie_name[] = "__Host-door";
static const char separator[] = ";";

core_str_t sessioncheck_cookie_name(void) { return (core_str_t){cookie_name, sizeof cookie_name - 1u}; }

static bool blank(char sign) { return sign == ' ' || sign == '\t'; }

void sessioncheck_clear(volatile unsigned char *bytes, size_t len) {
    for (size_t index = 0; index < len; index++) {
        bytes[index] = 0;
    }
}

static core_str_t without_blanks_before(core_str_t text) {
    size_t start = 0;
    while (start < text.len && blank(text.ptr[start])) {
        start++;
    }
    return start == 0 ? text : (core_str_t){text.ptr + start, text.len - start};
}

bool sessioncheck_door_cookie(core_str_t pair, core_str_t *rest) {
    core_str_t name = sessioncheck_cookie_name();
    core_str_t text = without_blanks_before(pair);
    if (!core_str_starts_with(text, name)) {
        return false;
    }
    text = (core_str_t){text.ptr + name.len, text.len - name.len};
    if (text.len != 0 && text.ptr[0] != '=' && !blank(text.ptr[0])) {
        return false;
    }
    *rest = text;
    return true;
}

static uint32_t door_cookies(core_str_t line, core_str_t *rest) {
    core_str_t mark = {separator, sizeof separator - 1u};
    core_str_t pair;
    core_str_t tail = line;
    uint32_t count = 0;
    bool more = true;
    while (more) {
        more = core_str_split_once(tail, mark, &pair, &tail);
        if (sessioncheck_door_cookie(pair, rest)) {
            count++;
        }
    }
    return count;
}

bool sessioncheck_token(core_str_t line, uint8_t token[SESSIONCHECK_TOKEN_BYTES]) {
    core_str_t rest = {NULL, 0};
    core_str_t signs;
    size_t len = 0;
    if (door_cookies(line, &rest) != 1u) {
        return false;
    }
    if (rest.len == 0 || rest.ptr[0] != '=') {
        return false;
    }
    signs = (core_str_t){rest.ptr + 1, rest.len - 1u};
    return claims_decode(signs, token, SESSIONCHECK_TOKEN_BYTES, &len) == CLAIMS_OK && len == SESSIONCHECK_TOKEN_BYTES;
}
