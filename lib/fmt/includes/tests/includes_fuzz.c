#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/includes/includes.h"

enum { FUZZ_BYTES = 1000, FUZZ_ROOM = FUZZ_BYTES + 1 };

typedef struct fuzz_text {
    size_t length;
    size_t begin;
    char bytes[FUZZ_ROOM];
    uint32_t lines[FUZZ_ROOM];
} fuzz_text;

typedef struct fuzz_rows {
    uint32_t count;
    includes_row rows[INCLUDES_ROWS];
} fuzz_rows;

typedef struct fuzz_named {
    const char *word;
    includes_kind kind;
} fuzz_named;

static const char *const fuzz_pieces[] = {
    "\"", "'",     "\\",    "\n",       "\\\n", "/", "*",  "/*", "*/",   "//",    "#", "include", " ", "<a.h>",
    "\"b.h\"",     "__DATE__", "x",     "_",    "%:", "9", "\r\n", "embed", "<", ">", ".",
    "." "incbin",  "#include ", "#include <a//b.h>", "#include \"/*\"", "__has_include", "import", "." "include",
    "\r", "\\ \n", "\\\r", "\t", "\xEF\xBB\xBF",
};

static const fuzz_named fuzz_directives[] = {
    {"include_next", INCLUDES_UNCLEAR},
    {"import", INCLUDES_UNCLEAR},
    {"embed", INCLUDES_EMBED},
    {NULL, INCLUDES_NOTHING},
};
static const fuzz_named fuzz_assembler[] = {{"incbin", INCLUDES_BINARY}, {"include", INCLUDES_BINARY}, {NULL, INCLUDES_NOTHING}};
static const fuzz_named fuzz_words[] = {
    {"__has_include", INCLUDES_ASKS}, {"__has_include_next", INCLUDES_ASKS}, {"__has_embed", INCLUDES_ASKS}, {"__DATE__", INCLUDES_CLOCK},
    {"__TIME__", INCLUDES_CLOCK},     {"__TIMESTAMP__", INCLUDES_CLOCK},     {NULL, INCLUDES_NOTHING},
};

static char fuzz_source[FUZZ_BYTES];
static fuzz_text fuzz_joined;
static fuzz_text fuzz_plain;
static fuzz_rows fuzz_wanted;
static fuzz_rows fuzz_first;
static fuzz_rows fuzz_second;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static void fuzz_put(fuzz_text *into, char byte, uint32_t line) {
    fuzz_require(into->length < FUZZ_ROOM);
    into->bytes[into->length] = byte;
    into->lines[into->length] = line;
    into->length++;
}

static bool fuzz_starts(const char *bytes, size_t left, const char *with) {
    size_t length = strlen(with);
    return left >= length && memcmp(bytes, with, length) == 0;
}

static size_t fuzz_line_end(core_str_t text, size_t place) {
    if (fuzz_starts(text.ptr + place, text.len - place, "\r\n")) return 2;
    return place < text.len && (text.ptr[place] == '\r' || text.ptr[place] == '\n') ? 1u : 0u;
}

static size_t fuzz_joint(core_str_t text, size_t place) {
    size_t behind = place + 1u;
    size_t end;
    if (text.ptr[place] != '\\') return 0;
    while (behind < text.len && strchr(" \t\v\f", text.ptr[behind]) != NULL) behind++;
    end = fuzz_line_end(text, behind);
    return end == 0 ? 0 : behind + end - place;
}

static void fuzz_join(core_str_t text) {
    uint32_t line = 1;
    size_t place = fuzz_starts(text.ptr, text.len, "\xEF\xBB\xBF") ? 3u : 0u;
    fuzz_joined.length = 0;
    while (place < text.len) {
        size_t skip = fuzz_joint(text, place);
        size_t end = fuzz_line_end(text, place);
        if (skip == 0) fuzz_put(&fuzz_joined, end != 0 ? '\n' : text.ptr[place], line);
        line += skip != 0 || end != 0 ? 1u : 0u;
        place += skip + end != 0 ? skip + end : 1u;
    }
    fuzz_put(&fuzz_joined, '\n', line);
}

static size_t fuzz_skip(const fuzz_text *text, size_t place, const char *any) {
    while (place < text->length && strchr(any, text->bytes[place]) != NULL) place++;
    return place;
}

static size_t fuzz_word_end(const fuzz_text *text, size_t place) {
    return fuzz_skip(text, place, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_");
}

static size_t fuzz_name_end(const fuzz_text *text, size_t place) {
    char close = text->bytes[place] == '<' ? '>' : '"';
    size_t end = place + 1u;
    if (text->bytes[place] != '<' && text->bytes[place] != '"') return 0;
    while (text->bytes[end] != '\n' && text->bytes[end] != close) end++;
    if (text->bytes[end] != close || end == place + 1u || text->lines[end] != text->lines[place]) return 0;
    return end + 1u;
}

static size_t fuzz_literal_end(const fuzz_text *text, size_t place) {
    char quote = text->bytes[place];
    size_t end = place + 1u;
    while (text->bytes[end] != '\n') {
        if (text->bytes[end] == quote) return end + 1u;
        end += text->bytes[end] == '\\' && text->bytes[end + 1u] != '\n' ? 2u : 1u;
    }
    return end;
}

static size_t fuzz_head(const fuzz_text *text, size_t begin) {
    size_t place = fuzz_skip(text, begin, " \t\v\f");
    size_t left = text->length - place;
    if (left == 0) return begin;
    if (text->bytes[place] == '#') return fuzz_skip(text, place + 1u, " \t\v\f");
    return fuzz_starts(text->bytes + place, left, "%:") ? fuzz_skip(text, place + 2u, " \t\v\f") : begin;
}

static bool fuzz_wants_name(const fuzz_text *text) {
    size_t place = fuzz_head(text, text->begin);
    size_t end = fuzz_word_end(text, place);
    if (place == text->begin || end - place != strlen("include") || memcmp(text->bytes + place, "include", end - place) != 0) return false;
    return fuzz_skip(text, end, " \t\v\f") == text->length;
}

static size_t fuzz_comment_end(const fuzz_text *text, size_t place) {
    bool block = fuzz_starts(text->bytes + place, text->length - place, "/*");
    if (!block && !fuzz_starts(text->bytes + place, text->length - place, "//")) return place;
    place += 2u;
    while (place < text->length) {
        if (block && fuzz_starts(text->bytes + place, text->length - place, "*/")) return place + 2u;
        if (!block && text->bytes[place] == '\n') return place;
        place++;
    }
    return place;
}

static size_t fuzz_whole_end(const fuzz_text *text, size_t place) {
    size_t end = fuzz_wants_name(&fuzz_plain) ? fuzz_name_end(text, place) : 0u;
    if (end != 0) return end;
    return text->bytes[place] == '"' || text->bytes[place] == '\'' ? fuzz_literal_end(text, place) : place + 1u;
}

static void fuzz_uncomment(void) {
    const fuzz_text *text = &fuzz_joined;
    size_t place = 0;
    fuzz_plain.length = 0;
    fuzz_plain.begin = 0;
    while (place < text->length) {
        size_t end = fuzz_comment_end(text, place);
        if (end != place) {
            fuzz_put(&fuzz_plain, ' ', 0);
            place = end;
            continue;
        }
        end = fuzz_whole_end(text, place);
        for (; place < end; place++) fuzz_put(&fuzz_plain, text->bytes[place], text->lines[place]);
        if (text->bytes[end - 1u] == '\n') fuzz_plain.begin = fuzz_plain.length;
    }
    if (fuzz_plain.bytes[fuzz_plain.length - 1u] != '\n') fuzz_put(&fuzz_plain, '\n', 0);
}

static void fuzz_want(includes_kind kind, uint32_t line) {
    if (kind == INCLUDES_NOTHING) return;
    fuzz_require(fuzz_wanted.count < INCLUDES_ROWS);
    fuzz_wanted.rows[fuzz_wanted.count] = (includes_row){.line = line, .kind = kind};
    fuzz_wanted.count++;
}

static includes_kind fuzz_kind(const fuzz_named *names, size_t place, size_t end) {
    const fuzz_named *name = names;
    while (name->word != NULL && (strlen(name->word) != end - place || memcmp(name->word, fuzz_plain.bytes + place, end - place) != 0)) name++;
    return name->kind;
}

static size_t fuzz_search_head(size_t begin) {
    const fuzz_text *text = &fuzz_plain;
    size_t place = fuzz_head(text, begin);
    size_t end = fuzz_word_end(text, place);
    uint32_t line = text->lines[fuzz_skip(text, begin, " \t\v\f")];
    size_t close;
    if (place == begin) return begin;
    fuzz_want(fuzz_kind(fuzz_directives, place, end), line);
    if (end - place != strlen("include") || memcmp(text->bytes + place, "include", end - place) != 0) return end;
    place = fuzz_skip(text, end, " \t\v\f");
    close = fuzz_name_end(text, place);
    if (close == 0) {
        fuzz_want(INCLUDES_UNCLEAR, line);
        return place;
    }
    fuzz_want(text->bytes[place] == '<' ? INCLUDES_ANGLED : INCLUDES_QUOTED, line);
    return close;
}

static size_t fuzz_search_literal(size_t place) {
    size_t end = fuzz_literal_end(&fuzz_plain, place);
    for (place++; place < end; place++) {
        if (fuzz_plain.bytes[place] == '\\') {
            place++;
        } else if (fuzz_plain.bytes[place] == '.') {
            fuzz_want(fuzz_kind(fuzz_assembler, place + 1u, fuzz_word_end(&fuzz_plain, place + 1u)), fuzz_plain.lines[place]);
        }
    }
    return end;
}

static size_t fuzz_search_line(size_t begin) {
    size_t place = fuzz_search_head(begin);
    while (fuzz_plain.bytes[place] != '\n') {
        size_t end = fuzz_word_end(&fuzz_plain, place);
        if (fuzz_plain.bytes[place] == '"' || fuzz_plain.bytes[place] == '\'') {
            place = fuzz_search_literal(place);
        } else if (end != place) {
            fuzz_want(fuzz_kind(fuzz_words, place, end), fuzz_plain.lines[place]);
            place = end;
        } else {
            place++;
        }
    }
    return place + 1u;
}

static void fuzz_compare(core_str_t text) {
    fuzz_join(text);
    fuzz_uncomment();
    fuzz_wanted.count = 0;
    for (size_t place = 0; place < fuzz_plain.length;) place = fuzz_search_line(place);
    fuzz_require(fuzz_wanted.count == fuzz_first.count);
    for (uint32_t index = 0; index < fuzz_wanted.count; index++) {
        fuzz_require(fuzz_wanted.rows[index].kind == fuzz_first.rows[index].kind);
        fuzz_require(fuzz_wanted.rows[index].line == fuzz_first.rows[index].line);
    }
}

static void fuzz_check_row(core_str_t text, uint32_t index, uint32_t lines) {
    const includes_row *row = &fuzz_first.rows[index];
    const includes_row *again = &fuzz_second.rows[index];
    uint32_t before = index == 0 ? 1u : fuzz_first.rows[index - 1u].line;
    fuzz_require(row->line >= before && row->line <= lines);
    fuzz_require(row->name.len == 0 || (row->name.ptr >= text.ptr && row->name.ptr + row->name.len <= text.ptr + text.len));
    fuzz_require(row->name.ptr == again->name.ptr && row->name.len == again->name.len);
    fuzz_require(row->line == again->line && row->kind == again->kind);
}

static bool fuzz_has(void *context, core_str_t path) {
    size_t begin = 0;
    (void)context;
    fuzz_require(path.len > 0 && path.len < INCLUDES_PATH_BYTES && path.ptr[path.len] == '\0');
    for (size_t place = 0; place <= path.len; place++) {
        size_t length = place - begin;
        if (place < path.len && path.ptr[place] != '/') continue;
        fuzz_require(length != 0 && !(length == 1 && path.ptr[begin] == '.'));
        fuzz_require(!(length == 2 && path.ptr[begin] == '.' && path.ptr[begin + 1u] == '.'));
        begin = place + 1u;
    }
    return false;
}

static void fuzz_find(core_str_t text, includes_row row) {
    static const core_str_t roots[] = {{"", 0}, {"gate", 4}};
    includes_port port = {.has = fuzz_has, .roots = roots, .root_count = 2};
    includes_path path;
    fuzz_require(!includes_find(&port, text, &row, &path));
}

static void fuzz_read(size_t length) {
    core_str_t text = {fuzz_source, length};
    includes_answer first = includes_read(text, fuzz_first.rows, INCLUDES_ROWS);
    includes_answer second = includes_read(text, fuzz_second.rows, INCLUDES_ROWS);
    uint32_t lines = 1;
    fuzz_require(first.code == second.code && first.count == second.count);
    fuzz_find((core_str_t){fuzz_source, length / 2u}, (includes_row){{fuzz_source + length / 2u, length - length / 2u}, 1, INCLUDES_QUOTED});
    if (memchr(fuzz_source, 0, length) != NULL) {
        fuzz_require(first.code == INCLUDES_NOT_TEXT && first.count == 0);
        return;
    }
    fuzz_require(first.code == INCLUDES_READ);
    fuzz_first.count = first.count;
    for (size_t place = 0; place < length; place++) lines += fuzz_line_end(text, place) == 1u ? 1u : 0u;
    for (uint32_t index = 0; index < first.count; index++) fuzz_check_row(text, index, lines);
    if (first.count != 0) fuzz_find(text, fuzz_first.rows[0]);
    fuzz_compare(text);
}

static size_t fuzz_fill(size_t used, const void *bytes, size_t length) {
    size_t room = sizeof fuzz_source - used;
    size_t count = length < room ? length : room;
    if (count > 0) memcpy(fuzz_source + used, bytes, count);
    return used + count;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t used = 0;
    fuzz_read(fuzz_fill(0, data, size));
    for (size_t place = 0; place < size; place++) {
        const char *piece = fuzz_pieces[data[place] % (sizeof fuzz_pieces / sizeof fuzz_pieces[0])];
        used = fuzz_fill(used, piece, strlen(piece));
    }
    fuzz_read(used);
    return 0;
}
