#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/diffrows/diffrows.h"
#include "lib/view/diffrows/src/diffrows_internal.h"

enum { ESCAPES = 9, ESCAPE_BYTES = 2, OCTAL = 8, OCTAL_BYTES = 4, QUOTES = 2 };

typedef struct escape {
    char letter;
    uint8_t byte;
} escape;

static const escape escapes[ESCAPES] = {{'a', '\a'}, {'b', '\b'}, {'t', '\t'},  {'n', '\n'},  {'v', '\v'},
                                        {'f', '\f'}, {'r', '\r'}, {'"', '"'}, {'\\', '\\'}};

static size_t read_octal(core_str_t rest, uint8_t *byte) {
    uint32_t value = 0;
    if (rest.len < OCTAL_BYTES) return 0;
    for (size_t index = 1; index < OCTAL_BYTES; index++) {
        uint32_t digit;
        if (!diffrows_digit(rest.ptr[index], OCTAL, &digit)) return 0;
        value = value * OCTAL + digit;
    }
    if (value > UINT8_MAX) return 0;
    *byte = value & UINT8_MAX;
    return OCTAL_BYTES;
}

static size_t read_byte(core_str_t rest, uint8_t *byte) {
    memcpy(byte, rest.ptr, sizeof *byte);
    if (rest.ptr[0] == '"') return 0;
    if (rest.ptr[0] != '\\') return 1;
    for (size_t index = 0; index < ESCAPES && rest.len >= ESCAPE_BYTES; index++) {
        if (escapes[index].letter != rest.ptr[1]) continue;
        *byte = escapes[index].byte;
        return ESCAPE_BYTES;
    }
    return read_octal(rest, byte);
}

static bool is_quoted_well(core_str_t text) {
    while (text.len != 0) {
        uint8_t byte;
        size_t used = read_byte(text, &byte);
        if (used == 0) return false;
        text = (core_str_t){.ptr = text.ptr + used, .len = text.len - used};
    }
    return true;
}

bool diffrows_read_name(core_str_t patch, core_str_t text, diffrows_name *name) {
    bool quoted = text.len >= QUOTES && text.ptr[0] == '"';
    if (quoted) {
        if (text.ptr[text.len - 1u] != '"') return false;
        text = (core_str_t){.ptr = text.ptr + 1, .len = text.len - QUOTES};
    }
    if (text.len == 0 || (quoted && !is_quoted_well(text))) return false;
    *name = (diffrows_name){.place = (size_t)(text.ptr - patch.ptr), .length = text.len, .quoted = quoted};
    return true;
}

void diffrows_put_name(core_str_t patch, const diffrows_name *name, core_buf_t *path) {
    core_str_t rest = {.ptr = patch.ptr + name->place, .len = name->length};
    while (rest.len != 0 && !core_buf_overflow(path)) {
        size_t used = 1;
        uint8_t byte;
        memcpy(&byte, rest.ptr, sizeof byte);
        if (name->quoted) used = read_byte(rest, &byte);
        core_buf_put(path, &byte, sizeof byte);
        rest = (core_str_t){.ptr = rest.ptr + used, .len = rest.len - used};
    }
}
