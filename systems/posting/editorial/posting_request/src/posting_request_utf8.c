#include <string.h>

#include "systems/posting/editorial/posting_request/posting_request.h"

static const size_t EDIT_ESCAPE_PARITY = 2u;

static bool edit_quote_escaped(core_str_t args, size_t quote) {
    size_t slashes = 0;
    while (slashes < quote && args.ptr[quote - slashes - 1u] == '\\') slashes += 1u;
    return slashes % EDIT_ESCAPE_PARITY != 0;
}

static size_t edit_opening_quote(core_str_t args, size_t offset) {
    size_t cursor = offset;
    while (cursor > 0) {
        cursor -= 1u;
        if (args.ptr[cursor] == '"' && !edit_quote_escaped(args, cursor)) return cursor;
    }
    return args.len;
}

static size_t edit_before_blanks(core_str_t args, size_t end) {
    size_t cursor = end;
    while (cursor > 0 && strchr(" \t\r\n", args.ptr[cursor - 1u]) != NULL) cursor -= 1u;
    return cursor;
}

static bool edit_value_of_text(core_str_t args, size_t quote) {
    static const char key[] = "\"text\"";
    size_t width = sizeof key - 1u;
    size_t cursor = edit_before_blanks(args, quote);
    if (cursor == 0 || args.ptr[cursor - 1u] != ':') return false;
    cursor = edit_before_blanks(args, cursor - 1u);
    return cursor >= width && memcmp(args.ptr + cursor - width, key, width) == 0;
}

bool posting_request_text_not_utf8(core_str_t args, core_arena_t *arena) {
    const json_value_t *root = NULL;
    size_t offset = 0;
    size_t quote;
    if (json_parse(arena, args, NULL, (json_output_t){&root, &offset}) != JSON_E_UTF8 || offset > args.len) return false;
    quote = edit_opening_quote(args, offset);
    return quote < args.len && edit_value_of_text(args, quote);
}
