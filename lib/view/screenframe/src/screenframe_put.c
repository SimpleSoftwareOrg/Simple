#include "lib/fmt/jutf8/jutf8.h"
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
    json_w_start(&writer, out);
    json_w_string(&writer, text);
}

void frame_put_value(core_buf_t *out, const json_value_t *value) {
    if (!json_write(out, value)) core_buf_put(out, NULL, 1);
}

void frame_name(core_buf_t *out, core_str_t name) {
    const unsigned char *bytes = (const unsigned char *)name.ptr;
    size_t place = 0;
    while (place < name.len) {
        size_t length = json_utf8_seq_len(bytes + place, name.len - place);
        size_t taken = length == 0 ? name.len - place : length;
        bool seen = length == 0 || !json_utf8_hidden(bytes + place, length) || json_utf8_in_emoji(bytes, name.len, place);
        if (seen) core_buf_put(out, name.ptr + place, taken);
        place += taken;
    }
}

void frame_begin_words(frame_work *work, const char *pattern, core_str_t name) {
    core_buf_truncate(&work->words, 0);
    for (const char *letter = pattern; *letter != '\0'; letter++) {
        if (*letter == '~') {
            frame_name(&work->words, name);
        } else {
            core_buf_put_char(&work->words, *letter);
        }
    }
}

core_str_t frame_words(frame_work *work, const char *pattern, core_str_t name) {
    frame_begin_words(work, pattern, name);
    return core_buf_str(&work->words);
}

core_str_t frame_key(const json_value_t *part, const char *key) {
    core_str_t text = {0};
    return json_get_str(json_obj_get(part, core_str_from_cstr(key)), &text) ? text : (core_str_t){0};
}

static bool put_ends(core_str_t text, const char *end) {
    core_str_t last = core_str_from_cstr(end);
    return text.len >= last.len && core_str_eq((core_str_t){.ptr = text.ptr + text.len - last.len, .len = last.len}, last);
}

bool frame_text_stands(const json_value_t *part) {
    core_str_t name = frame_key(part, "id");
    const json_value_t *text = json_obj_get(part, core_str_from_cstr("text"));
    if (screendoc_text_stands(part)) return true;
    if (!core_str_starts_with(name, core_str_from_cstr("_")) || !put_ends(name, "_title")) return false;
    if (json_obj_get(part, core_str_from_cstr("juiVerbatim")) != NULL) return false;
    return json_len(text) == 1 && frame_key(text, "@path").len > 0;
}
