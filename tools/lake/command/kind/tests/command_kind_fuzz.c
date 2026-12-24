#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "tools/lake/command/kind/command_kind.h"

enum { FUZZ_TEXT_BYTES = 8192 };

static const char *const fuzz_parts[] = {
    "$(", ")", "\"", "'", "`", "\\", "\n", " ", ";", "|", "&&", "<<END\n", "END\n", "bash -c ", "${", "}", "$((", "((", "))", "[[ ",
    " ]]", "case a in ", ";;", "esac", "while ", "; do ", "done", "sleep 5", "git ", "-C ", "--no-pager ", "timeout ", "lane ", "x=(",
    "a", "/", "=", "123456", "2>&1", ">", "<(", "$'", "#", "f() ", "python3 ", "-u ", "log", "<<-'E'\n", "\tE\n", "?"};

static command_scan fuzz_scan;
static command_kinds fuzz_kinds;
static char fuzz_text[FUZZ_TEXT_BYTES];

static void expect(bool holds) {
    if (!holds) abort();
}

static bool is_allowed(char byte) {
    if ((byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') || (byte >= '0' && byte <= '9')) return true;
    return byte != '\0' && strchr("_.+-? ", byte) != NULL;
}

static void check_kind(core_str_t command) {
    static const core_str_t names[] = {{"lane", 4}};
    static const command_words pass = {names, 1};
    const core_str_t mark = {"sleep:", 6};
    char text[COMMAND_KIND_BYTES + 1];
    core_buf_t written;
    core_str_t kind;
    size_t index;
    expect(core_buf_init(&written, text, sizeof text));
    expect(command_kind(&fuzz_scan, &pass, command, &written));
    kind = core_buf_str(&written);
    expect(kind.len > 0);
    for (index = core_str_starts_with(kind, mark) ? mark.len : 0; index < kind.len; index++) expect(is_allowed(kind.ptr[index]));
}

static bool count_line(void *context, const char *text, size_t length) {
    size_t *lines = context;
    expect(length > 1 && text[length - 1] == '\n' && memchr(text, '\n', length - 1) == NULL);
    ++*lines;
    return true;
}

static void check_lines(core_str_t bytes) {
    static const command_words none = {NULL, 0};
    size_t lines = 0;
    size_t expected = bytes.len > 0 && bytes.ptr[bytes.len - 1] != '\n' ? 1 : 0;
    size_t index;
    for (index = 0; index < bytes.len; index++) expected += bytes.ptr[index] == '\n' ? 1 : 0;
    command_kinds_start(&fuzz_kinds, &none, count_line, &lines);
    expect(command_kinds_feed(&fuzz_kinds, bytes) && command_kinds_end(&fuzz_kinds));
    expect(lines == expected);
}

static core_str_t build_text(const uint8_t *data, size_t size) {
    core_buf_t text;
    size_t index;
    expect(core_buf_init(&text, fuzz_text, sizeof fuzz_text));
    for (index = 0; index < size; index++) {
        core_buf_put_str(&text, core_str_from_cstr(fuzz_parts[data[index] % (sizeof fuzz_parts / sizeof fuzz_parts[0])]));
    }
    return core_buf_str(&text);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const core_str_t raw = {(const char *)data, size};
    check_kind(raw);
    check_kind(build_text(data, size));
    check_lines(raw);
    return 0;
}
