#include <string.h>

#include "lib/ds/shwrite/src/shwrite_internal.h"
#include "lib/fmt/jutf8/jutf8.h"

bool shwrite_is(core_str_t text, const char *word) {
    return core_str_eq(text, core_str_from_cstr(word));
}

bool shwrite_begins(core_str_t text, char byte) {
    return text.len != 0 && text.ptr[0] == byte;
}

core_str_t shwrite_behind(core_str_t text, size_t bytes) {
    return bytes == 0 ? text : (core_str_t){text.ptr + bytes, text.len - bytes};
}

bool shwrite_is_option(core_str_t word) {
    return word.len > 1 && word.ptr[0] == '-';
}

static bool is_blank(char byte) {
    return byte == ' ' || byte == '\t' || byte == '\r' || byte == '\n';
}

bool shwrite_sign_ok(core_str_t sign) {
    if (sign.len == 0 || sign.len > SHWRITE_SIGN_MAX) return false;
    for (size_t index = 0; index < sign.len; index++) {
        if (is_blank(sign.ptr[index])) return false;
    }
    return true;
}

bool shwrite_line_next(core_str_t text, size_t *offset, shwrite_line *line) {
    if (*offset >= text.len) return false;
    size_t start = *offset;
    const char *found = memchr(text.ptr + start, '\n', text.len - start);
    size_t end = found == NULL ? text.len : (size_t)(found - text.ptr) + 1u;
    line->number++;
    line->start = start;
    line->end = end;
    line->text = (core_str_t){text.ptr + start, end - start};
    *offset = end;
    return true;
}

void shwrite_say_begin(shwrite_work *work) {
    CORE_BUF_START(&work->text, work->said->text);
    core_buf_put_str(&work->text, work->name);
    core_buf_put(&work->text, ": ", sizeof ": " - 1u);
}

void shwrite_say_put(shwrite_work *work, const char *text) {
    core_buf_put_str(&work->text, core_str_from_cstr(text));
}

void shwrite_say_str(shwrite_work *work, core_str_t text) {
    core_buf_put_str(&work->text, text);
}

void shwrite_say_num(shwrite_work *work, uint64_t value) {
    core_buf_put_u64(&work->text, value);
}

void shwrite_say_end(shwrite_work *work) {
    core_buf_put_char(&work->text, '\n');
    size_t len = core_buf_len(&work->text);
    if (core_buf_overflow(&work->text)) {
        if (len >= SHWRITE_SAID - 1u) len = SHWRITE_SAID - sizeof "\n";
        work->said->text[len] = '\n';
        work->said->text[len + 1u] = '\0';
        len++;
    }
    work->said->length = len;
}

bool shwrite_refuse(shwrite_work *work, const char *text) {
    shwrite_say_begin(work);
    shwrite_say_put(work, text);
    shwrite_say_end(work);
    work->said->exit_code = 1;
    work->answer = SHWRITE_REFUSED;
    return false;
}

bool shwrite_refuse_path(shwrite_work *work, core_str_t path, const char *after) {
    shwrite_say_begin(work);
    shwrite_say_str(work, path);
    shwrite_say_put(work, after);
    shwrite_say_end(work);
    work->said->exit_code = 1;
    work->answer = SHWRITE_REFUSED;
    return false;
}

bool shwrite_other(shwrite_work *work) {
    work->said->length = 0;
    work->said->text[0] = '\0';
    work->said->exit_code = 0;
    work->answer = SHWRITE_NOT_OURS;
    return false;
}

bool shwrite_other_text(shwrite_work *work, const char *text) {
    return work->own ? shwrite_refuse(work, text) : shwrite_other(work);
}

bool shwrite_other_path(shwrite_work *work, core_str_t path, const char *after) {
    if (!work->own) return shwrite_other(work);
    return shwrite_refuse_path(work, path, after);
}

static bool refuse_quoted(shwrite_work *work, core_str_t word, const char *after) {
    shwrite_say_begin(work);
    core_buf_put_char(&work->text, '"');
    shwrite_say_str(work, word);
    core_buf_put_char(&work->text, '"');
    shwrite_say_put(work, after);
    shwrite_say_end(work);
    work->said->exit_code = 1;
    work->answer = SHWRITE_REFUSED;
    return false;
}

bool shwrite_other_quoted(shwrite_work *work, core_str_t word, const char *after) {
    return work->own ? refuse_quoted(work, word, after) : shwrite_other(work);
}

core_str_t shwrite_clip(core_str_t text) {
    if (text.len <= SHWRITE_SHOWN_MAX) return text;
    size_t len = SHWRITE_SHOWN_MAX;
    while (len > 0 && ((uint8_t)text.ptr[len] & ~UTF8_CONTINUATION_MASK) == UTF8_CONTINUATION) len--;
    return (core_str_t){text.ptr, len};
}

bool shwrite_refuse_option(shwrite_work *work, core_str_t word, const char *after) {
    size_t offset = 0;
    shwrite_line line = {0};
    (void)shwrite_line_next(word, &offset, &line);
    if (line.text.len != 0 && line.text.ptr[line.text.len - 1u] == '\n') line.text.len--;
    return refuse_quoted(work, shwrite_clip(line.text), after);
}
