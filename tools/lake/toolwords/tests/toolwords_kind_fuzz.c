#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "tools/lake/toolwords/toolwords.h"

enum { FUZZ_TEXT_BYTES = 2048 };

static const char *const fuzz_parts[] = {
    "ws ", "ws  ", "ws\t", "results", "wait", "done", "scope", "row", "move", "prove", "help", "secretmarker",
    "done-it", "news done", "&&", "||", ";", "|", "(", ")", "\n", " ", "'", "\"", "replace ", "cat ", "sleep 1",
    "while true; do ", "done ", "git status", "a+b", "?", "\t", "-x", "123456",
};

static command_scan fuzz_scan;
static command_scan base_scan;
static char fuzz_text[FUZZ_TEXT_BYTES];
static char stripped_text[COMMAND_KIND_BYTES + 1];
static char base_text[COMMAND_KIND_BYTES + 1];
static char kind_text[TOOLWORDS_KIND_BYTES];

static void expect(bool holds) {
    if (!holds) abort();
}

static bool is_allowed(char byte) {
    bool lower = byte >= 'a' && byte <= 'z';
    bool upper = byte >= 'A' && byte <= 'Z';
    bool digit = byte >= '0' && byte <= '9';
    if (lower || upper || digit) return true;
    return byte != '\0' && strchr("_.+?: -", byte) != NULL;
}

static bool is_own_word(core_str_t word) {
    static const char *const names[] = {"results", "wait", "done", "scope", "row", "move", "prove", "help"};
    size_t index;
    for (index = 0; index < sizeof names / sizeof names[0]; index++) {
        if (core_str_eq(word, core_str_from_cstr(names[index]))) return true;
    }
    return false;
}

static void check_ws_part(core_str_t part, core_buf_t *stripped) {
    const core_str_t ws_prefix = {"ws ", 3};
    if (core_str_starts_with(part, ws_prefix)) {
        core_str_t word = {part.ptr + ws_prefix.len, part.len - ws_prefix.len};
        expect(is_own_word(word));
        core_buf_put_str(stripped, (core_str_t){"ws", 2});
        return;
    }
    core_buf_put_str(stripped, part);
}

static void check_matches_base(core_str_t kind, core_str_t command) {
    static const command_words none = {NULL, 0};
    const core_str_t sleep_mark = {"sleep:", 6};
    const core_str_t plus = {"+", 1};
    core_buf_t stripped;
    core_buf_t base;
    core_str_t part;
    core_str_t rest;
    (void)core_buf_init(&stripped, stripped_text, sizeof stripped_text);
    (void)core_buf_init(&base, base_text, sizeof base_text);
    if (core_str_starts_with(kind, sleep_mark)) {
        core_buf_put_str(&stripped, sleep_mark);
        kind.ptr += sleep_mark.len;
        kind.len -= sleep_mark.len;
    }
    while (core_str_split_once(kind, plus, &part, &rest)) {
        check_ws_part(part, &stripped);
        core_buf_put_char(&stripped, '+');
        kind = rest;
    }
    check_ws_part(kind, &stripped);
    if (!command_kind(&base_scan, &none, command, &base) || core_buf_overflow(&base) || core_buf_len(&base) == 0) {
        expect(core_str_eq(core_buf_str(&stripped), (core_str_t){"?", 1}));
        return;
    }
    expect(core_str_eq(core_buf_str(&stripped), core_buf_str(&base)));
}

static void check_kind(core_str_t command) {
    uint8_t length = 0;
    uint8_t index;
    expect(toolwords_kind(&fuzz_scan, command, kind_text, &length));
    expect(length >= 1 && length <= TOOLWORDS_KIND_BYTES);
    for (index = 0; index < length; index++) expect(is_allowed(kind_text[index]));
    check_matches_base((core_str_t){kind_text, length}, command);
}

static core_str_t build_text(const uint8_t *data, size_t size) {
    core_buf_t text;
    size_t index;
    (void)core_buf_init(&text, fuzz_text, sizeof fuzz_text);
    for (index = 0; index < size; index++) {
        core_buf_put_str(&text, core_str_from_cstr(fuzz_parts[data[index] % (sizeof fuzz_parts / sizeof fuzz_parts[0])]));
    }
    return core_buf_str(&text);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    check_kind((core_str_t){(const char *)data, size});
    check_kind(build_text(data, size));
    return 0;
}
