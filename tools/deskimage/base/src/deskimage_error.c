#include <string.h>

#include "tools/deskimage/base/deskimage_base.h"

void deskimage_error_clear(deskimage_error *error) {
    if (error == NULL) {
        return;
    }
    error->text[0] = '\0';
    error->set = false;
}

static void deskimage_error_begin(deskimage_error *error, core_buf_t *buf) {
    error->set = true;
    error->text[0] = '\0';
    (void)core_buf_init(buf, error->text, sizeof error->text);
}

void deskimage_error_start_line(deskimage_error *error, core_buf_t *buf, const char *path, uint32_t line) {
    deskimage_error_begin(error, buf);
    core_buf_put_str(buf, core_str_from_cstr(path));
    core_buf_put_char(buf, ':');
    core_buf_put_u64(buf, line);
    core_buf_put_char(buf, ':');
    core_buf_put_char(buf, ' ');
}

void deskimage_error_start_file(deskimage_error *error, core_buf_t *buf, const char *path) {
    deskimage_error_begin(error, buf);
    core_buf_put_str(buf, core_str_from_cstr(path));
    core_buf_put_char(buf, ':');
    core_buf_put_char(buf, ' ');
}

void deskimage_error_start_bare(deskimage_error *error, core_buf_t *buf) {
    deskimage_error_begin(error, buf);
}

bool deskimage_error_text_line(deskimage_error *error, const char *path, uint32_t line, const char *text) {
    core_buf_t buf;
    deskimage_error_start_line(error, &buf, path, line);
    core_buf_put_str(&buf, core_str_from_cstr(text));
    return false;
}

bool deskimage_error_file_text(deskimage_error *error, const char *path, const char *text) {
    core_buf_t buf;
    deskimage_error_start_file(error, &buf, path);
    core_buf_put_str(&buf, core_str_from_cstr(text));
    return false;
}

bool deskimage_error_bare_text(deskimage_error *error, const char *text) {
    core_buf_t buf;
    deskimage_error_start_bare(error, &buf);
    core_buf_put_str(&buf, core_str_from_cstr(text));
    return false;
}

static void deskimage_repr_hex(core_buf_t *buf, unsigned char byte) {
    static const char digits[] = "0123456789abcdef";
    core_buf_put_str(buf, core_str_from_cstr("\\x"));
    core_buf_put_char(buf, digits[(byte >> 4) & 0x0fu]);
    core_buf_put_char(buf, digits[byte & 0x0fu]);
}

static bool deskimage_repr_prefers_double(core_str_t value) {
    bool has_single = false;
    bool has_double = false;
    for (size_t index = 0; index < value.len; index++) {
        unsigned char byte = (unsigned char)value.ptr[index];
        if (byte == '\'') {
            has_single = true;
        } else if (byte == '"') {
            has_double = true;
        }
    }
    return has_single && !has_double;
}

static void deskimage_repr_byte(core_buf_t *buf, unsigned char byte, char quote) {
    if (byte == (unsigned char)quote || byte == '\\') {
        core_buf_put_char(buf, '\\');
        core_buf_put_char(buf, (char)byte);
    } else if (byte == '\n') {
        core_buf_put_str(buf, core_str_from_cstr("\\n"));
    } else if (byte == '\r') {
        core_buf_put_str(buf, core_str_from_cstr("\\r"));
    } else if (byte == '\t') {
        core_buf_put_str(buf, core_str_from_cstr("\\t"));
    } else if (byte >= 0x20u && byte <= 0x7eu) {
        core_buf_put_char(buf, (char)byte);
    } else {
        deskimage_repr_hex(buf, byte);
    }
}

void deskimage_put_repr(core_buf_t *buf, core_str_t value) {
    char quote = deskimage_repr_prefers_double(value) ? '"' : '\'';
    core_buf_put_char(buf, quote);
    for (size_t index = 0; index < value.len; index++) {
        deskimage_repr_byte(buf, (unsigned char)value.ptr[index], quote);
    }
    core_buf_put_char(buf, quote);
}
