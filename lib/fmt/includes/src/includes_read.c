#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/includes/src/includes_internal.h"


static const char includes_utf8_mark[] = "\xEF\xBB\xBF";
typedef struct includes_reader {
    includes_cursor cursor;
    includes_row *rows;
    uint32_t room;
    uint32_t count;
    bool fresh;
    bool full;
} includes_reader;

typedef struct includes_named {
    const char *word;
    includes_kind kind;
} includes_named;

static const includes_named g_words[] = {
    {"__has_include", INCLUDES_ASKS}, {"__has_include_next", INCLUDES_ASKS}, {"__has_embed", INCLUDES_ASKS},
    {"__DATE__", INCLUDES_CLOCK},     {"__TIME__", INCLUDES_CLOCK},          {"__TIMESTAMP__", INCLUDES_CLOCK},
};

static void add(includes_reader *reader, core_str_t name, uint32_t line, includes_kind kind) {
    if (reader->count == reader->room) {
        reader->full = true;
        return;
    }
    reader->rows[reader->count] = (includes_row){name, line, kind};
    reader->count++;
}

static size_t name_end(const includes_cursor *cursor, char close) {
    size_t place = cursor->cur + 1u;
    while (place < cursor->stop && cursor->bytes[place] != close && includes_line_end(cursor, place) == 0) place++;
    return place < cursor->stop && cursor->bytes[place] == close ? place : cursor->cur;
}

static void read_header(includes_reader *reader, uint32_t line) {
    includes_cursor *cursor = &reader->cursor;
    size_t begin;
    size_t close;
    uint8_t mark;
    includes_blanks(cursor);
    mark = includes_look(cursor);
    begin = cursor->cur + 1u;
    close = mark == '"' || mark == '<' ? name_end(cursor, mark == '<' ? '>' : '"') : 0u;
    if (close <= begin) {
        add(reader, (core_str_t){NULL, 0}, line, INCLUDES_UNCLEAR);
        return;
    }
    add(reader, (core_str_t){cursor->bytes + begin, close - begin}, line, mark == '<' ? INCLUDES_ANGLED : INCLUDES_QUOTED);
    cursor->cur = close + 1u;
}

static void read_directive(includes_reader *reader) {
    char letters[INCLUDES_LETTERS + 1];
    uint32_t line = reader->cursor.line;
    core_str_t word;
    reader->fresh = false;
    if (includes_take(&reader->cursor) == '%') (void)includes_take(&reader->cursor);
    includes_blanks(&reader->cursor);
    word = includes_word(&reader->cursor, letters);
    if (strcmp(letters, "include") == 0) {
        read_header(reader, line);
    } else if (strcmp(letters, "include_next") == 0 || strcmp(letters, "import") == 0) {
        add(reader, word, line, INCLUDES_UNCLEAR);
    } else if (strcmp(letters, "embed") == 0) {
        add(reader, word, line, INCLUDES_EMBED);
    }
}

static void read_point(includes_reader *reader) {
    char letters[INCLUDES_LETTERS + 1];
    size_t point = reader->cursor.cur - 1u;
    uint32_t line = reader->cursor.line;
    core_str_t word = includes_word(&reader->cursor, letters);
    if (strcmp(letters, "incbin") == 0 || strcmp(letters, "include") == 0) {
        const char *begin = reader->cursor.bytes + point;
        add(reader, (core_str_t){begin, (size_t)(word.ptr - begin) + word.len}, line, INCLUDES_BINARY);
    }
}

static bool line_ends(includes_cursor *cursor) {
    uint8_t byte = includes_look(cursor);
    return byte == 0 || byte == '\n';
}

static void read_literal(includes_reader *reader) {
    includes_cursor *cursor = &reader->cursor;
    uint8_t quote = includes_take(cursor);
    while (!line_ends(cursor)) {
        uint8_t byte = includes_take(cursor);
        if (byte == quote) return;
        if (byte == '\\' && !line_ends(cursor)) (void)includes_take(cursor);
        if (byte == '.') read_point(reader);
    }
}

static void read_word(includes_reader *reader) {
    char letters[INCLUDES_LETTERS + 1];
    uint32_t line = reader->cursor.line;
    core_str_t word = includes_word(&reader->cursor, letters);
    for (size_t index = 0; index < sizeof g_words / sizeof g_words[0]; index++) {
        if (strcmp(letters, g_words[index].word) == 0) add(reader, word, line, g_words[index].kind);
    }
}

static void read_code(includes_reader *reader) {
    uint8_t byte = includes_look(&reader->cursor);
    reader->fresh = false;
    if (byte == '"' || byte == '\'') {
        read_literal(reader);
    } else if (includes_in_word(byte)) {
        read_word(reader);
    } else {
        (void)includes_take(&reader->cursor);
    }
}

static void read_next(includes_reader *reader) {
    uint8_t byte = includes_look(&reader->cursor);
    if (byte == '\n') {
        (void)includes_take(&reader->cursor);
        reader->fresh = true;
    } else if (includes_is_blank(byte)) {
        (void)includes_take(&reader->cursor);
    } else if (!includes_comment(&reader->cursor)) {
        if (reader->fresh && (byte == '#' || includes_opens(reader->cursor, '%', ':'))) {
            read_directive(reader);
        } else {
            read_code(reader);
        }
    }
}

includes_answer includes_read(core_str_t text, includes_row *rows, uint32_t room) {
    includes_reader reader = {.cursor = {text.ptr, 0, text.len, 1}, .rows = rows, .room = room, .fresh = true};
    if (text.len > INCLUDES_BYTES) return (includes_answer){INCLUDES_TOO_LARGE, 0};
    if (text.len != 0 && memchr(text.ptr, 0, text.len) != NULL) return (includes_answer){INCLUDES_NOT_TEXT, 0};
    if (core_str_starts_with(text, core_str_from_cstr(includes_utf8_mark))) reader.cursor.cur = sizeof includes_utf8_mark - 1u;
    while (includes_look(&reader.cursor) != 0 && !reader.full) read_next(&reader);
    return (includes_answer){reader.full ? INCLUDES_FULL : INCLUDES_READ, reader.count};
}
