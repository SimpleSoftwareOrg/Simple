#include "lib/fmt/jw/jw.h"
#include "lib/view/screenframe/src/screenframe_work.h"

void frame_put(core_buf_t *out, const char *pattern, core_str_t name) {
    for (const char *letter = pattern; *letter != '\0'; letter++) {
        if (*letter == '~') {
            core_buf_put_str(out, name);
        } else {
            char next = *letter;
            if (next == '\'') next = '"';
            core_buf_put_char(out, next);
        }
    }
}

void frame_put_string(core_buf_t *out, core_str_t text) {
    json_writer_t writer;
    json_w_init(&writer, out);
    json_w_string(&writer, text);
}

core_str_t frame_words(frame_work *work, const char *pattern, core_str_t name) {
    core_buf_truncate(&work->words, 0);
    for (const char *letter = pattern; *letter != '\0'; letter++) {
        if (*letter == '~') {
            core_buf_put_str(&work->words, name);
        } else {
            core_buf_put_char(&work->words, *letter);
        }
    }
    return core_buf_str(&work->words);
}

core_str_t frame_key(const json_value_t *part, const char *key) {
    core_str_t text = {0};
    json_get_str(json_obj_get(part, core_str_from_cstr(key)), &text);
    return text;
}
