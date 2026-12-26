#include <string.h>

#include "tools/design/stub/src/designstub_internal.h"

void designstub_put_str(core_buf_t *buf, const char *text) {
    core_buf_put_str(buf, core_str_from_cstr(text));
}

void designstub_fill(core_buf_t *buf, const char *form, const char *const *words) {
    const char *rest = form;
    const char *mark = strchr(rest, '$');
    while (mark != NULL) {
        core_buf_put(buf, rest, (size_t)(mark - rest));
        designstub_put_str(buf, words[mark[1] - '0']);
        rest = mark + 2;
        mark = strchr(rest, '$');
    }
    designstub_put_str(buf, rest);
}

static bool last_lines_fit(core_str_t text, size_t from) {
    size_t width = 0u;
    for (size_t index = from; index < text.len; index++) {
        width = text.ptr[index] == '\n' ? 0u : width + 1u;
        if (width > DESIGNSTUB_LINE_BYTES) return false;
    }
    return true;
}

void designstub_fill_row(core_buf_t *buf, designstub_row row, const char *const *words) {
    size_t before = core_buf_len(buf);
    designstub_fill(buf, row.one_line, words);
    if (core_buf_overflow(buf) || last_lines_fit(core_buf_str(buf), before)) return;
    core_buf_truncate(buf, before);
    designstub_fill(buf, row.broken, words);
}

void designstub_make_guard(char *path) {
    for (size_t index = 0; path[index] != '\0'; index++) {
        if (path[index] == '/' || path[index] == '.') path[index] = '_';
        if (path[index] >= 'a' && path[index] <= 'z') path[index] = (char)(path[index] - ('a' - 'A'));
    }
}

void designstub_join(char *path, designstub_target target) {
    core_buf_t buf;
    (void)core_buf_init(&buf, path, DESIGNSTUB_PATH_BYTES);
    designstub_fill(&buf, target.form, (const char *const[]){target.folder, target.name});
}

designstub_number designstub_decimal(uint64_t value) {
    designstub_number number = {{0}};
    core_buf_t buf;
    (void)core_buf_init(&buf, number.text, sizeof number.text);
    core_buf_put_u64(&buf, value);
    return number;
}
