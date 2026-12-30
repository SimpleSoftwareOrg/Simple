#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/shline/src/shline_internal.h"

enum { SHLINE_KEYWORD = 8, SHLINE_LINE_JOINT = sizeof "\\\n" - 1 };

typedef struct shline_named {
    const char *name;
    shline_sign sign;
} shline_named;

static const shline_named shline_names[] = {
    {"!", SHLINE_SIGN_NOT},          {"for", SHLINE_SIGN_FOR},        {"in", SHLINE_SIGN_IN},
    {"do", SHLINE_SIGN_DO},          {"done", SHLINE_SIGN_DONE},      {"if", SHLINE_SIGN_IF},
    {"then", SHLINE_SIGN_THEN},      {"elif", SHLINE_SIGN_ELSE_IF},   {"else", SHLINE_SIGN_ELSE},
    {"fi", SHLINE_SIGN_FI},          {"{", SHLINE_SIGN_FOREIGN},      {"[[", SHLINE_SIGN_FOREIGN},
    {"while", SHLINE_SIGN_FOREIGN},  {"until", SHLINE_SIGN_FOREIGN},  {"case", SHLINE_SIGN_FOREIGN},
    {"select", SHLINE_SIGN_FOREIGN}, {"time", SHLINE_SIGN_FOREIGN},   {"function", SHLINE_SIGN_FOREIGN},
    {"coproc", SHLINE_SIGN_FOREIGN}, {"}", SHLINE_SIGN_STRAY},        {"]]", SHLINE_SIGN_STRAY},
    {"esac", SHLINE_SIGN_STRAY},
};

bool shline_one_of(uint8_t byte, const char *bytes) {
    return byte != '\0' && strchr(bytes, byte) != NULL;
}

bool shline_ends_word(uint8_t byte) {
    return byte == '\0' || shline_one_of(byte, " \t\n;&|<>()");
}

bool shline_begins_name(uint8_t byte) {
    return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') || byte == '_';
}

bool shline_in_name(uint8_t byte) {
    return shline_begins_name(byte) || (byte >= '0' && byte <= '9');
}

uint8_t shline_look(shline_cursor *cursor) {
    while (cursor->stop - cursor->cur >= SHLINE_LINE_JOINT && memcmp(cursor->bytes + cursor->cur, "\\\n", SHLINE_LINE_JOINT) == 0) {
        cursor->cur += SHLINE_LINE_JOINT;
    }
    return cursor->cur < cursor->stop ? (uint8_t)cursor->bytes[cursor->cur] : 0u;
}

void shline_pass(shline_cursor *cursor) {
    if (shline_look(cursor) != '\0') {
        cursor->cur++;
    }
}

uint8_t shline_take(shline_cursor *cursor) {
    uint8_t byte = shline_look(cursor);
    shline_pass(cursor);
    return byte;
}

uint8_t shline_blanks(shline_cursor *cursor) {
    while (shline_one_of(shline_look(cursor), " \t")) {
        cursor->cur++;
    }
    return shline_look(cursor);
}

uint8_t shline_before(const shline_cursor *cursor) {
    size_t place = cursor->cur;
    while (place >= SHLINE_LINE_JOINT && memcmp(cursor->bytes + place - SHLINE_LINE_JOINT, "\\\n", SHLINE_LINE_JOINT) == 0) {
        place -= SHLINE_LINE_JOINT;
    }
    return place > 0u ? (uint8_t)cursor->bytes[place - 1u] : 0u;
}

static void shline_skip_quoted(shline_cursor *cursor, uint8_t quote) {
    while (cursor->cur < cursor->stop && (uint8_t)cursor->bytes[cursor->cur] != quote) {
        bool pair = quote == '"' && cursor->bytes[cursor->cur] == '\\' && cursor->stop - cursor->cur >= SHLINE_ESCAPED_BYTES;
        cursor->cur += pair ? SHLINE_ESCAPED_BYTES : 1u;
    }
    cursor->cur += cursor->cur < cursor->stop ? 1u : 0u;
}

static void shline_skip_name(shline_cursor *cursor) {
    if (shline_look(cursor) != '{') {
        return;
    }
    while (!shline_ends_word(shline_look(cursor)) && shline_look(cursor) != '}') {
        cursor->cur++;
    }
    if (shline_look(cursor) == '}') {
        cursor->cur++;
    }
}

void shline_skip(shline_cursor *cursor) {
    uint8_t byte = shline_take(cursor);
    if (byte == '\'' || byte == '"') {
        shline_skip_quoted(cursor, byte);
    } else if (byte == '\\' && cursor->cur < cursor->stop) {
        cursor->cur++;
    } else if (byte == '$') {
        shline_skip_name(cursor);
    }
}

bool shline_is_flow(shline_cursor cursor) {
    while (shline_one_of(shline_look(&cursor), "0123456789")) {
        cursor.cur++;
    }
    return shline_one_of(shline_look(&cursor), "<>");
}

bool shline_opens_process(shline_cursor cursor) {
    return shline_one_of(shline_take(&cursor), "<>") && shline_look(&cursor) == '(';
}

shline_sign shline_keyword(shline_cursor *cursor) {
    shline_cursor scan = *cursor;
    char name[SHLINE_KEYWORD + 1] = {0};
    size_t length = 0;
    while (length < SHLINE_KEYWORD && !shline_ends_word(shline_look(&scan))) {
        name[length] = (char)shline_take(&scan);
        length++;
    }
    if (!shline_ends_word(shline_look(&scan))) {
        return SHLINE_SIGN_NONE;
    }
    for (size_t index = 0; index < sizeof shline_names / sizeof shline_names[0]; index++) {
        if (strcmp(name, shline_names[index].name) == 0) {
            *cursor = scan;
            return shline_names[index].sign;
        }
    }
    return SHLINE_SIGN_NONE;
}
