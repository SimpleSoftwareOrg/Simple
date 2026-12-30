#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/marks/marks.h"

enum { TEXT_SIGNS = 5, TEXT_FIRST_SHOWN = 0x20, TEXT_DELETE = 0x7F, TEXT_HALF = 4, TEXT_LOW = 15, TEXT_TENTH = 10 };

static const unsigned char text_signs[TEXT_SIGNS] = {'"', '\\', '\n', '\r', '\t'};
static const char text_letters[TEXT_SIGNS] = {'"', '\\', 'n', 'r', 't'};
static const char text_digits[] = "0123456789abcdef";

static void put(core_buf_t *text, const char *words) { core_buf_put_str(text, core_str_from_cstr(words)); }

static bool text_is_shown(const unsigned char *bytes, size_t length, size_t place, size_t size) {
    if (size == 1) return true;
    return size != 0 && (!json_utf8_hidden(bytes + place, size) || json_utf8_in_emoji(bytes, length, place));
}

static void put_sign(core_buf_t *text, unsigned char sign) {
    for (size_t index = 0; index < TEXT_SIGNS; index++) {
        if (sign == text_signs[index]) {
            core_buf_put_char(text, '\\');
            core_buf_put_char(text, text_letters[index]);
            return;
        }
    }
    if (sign < TEXT_FIRST_SHOWN || sign == TEXT_DELETE) {
        put(text, "\\u00");
        core_buf_put_char(text, text_digits[sign >> TEXT_HALF]);
        core_buf_put_char(text, text_digits[sign & TEXT_LOW]);
        return;
    }
    core_buf_put(text, &sign, 1);
}

static void put_words(core_buf_t *text, core_str_t words, size_t most) {
    const unsigned char *bytes = (const unsigned char *)words.ptr;
    size_t place = 0;
    core_buf_put_char(text, '"');
    while (place < words.len) {
        size_t size = json_utf8_seq_len(bytes + place, words.len - place);
        size_t step = size == 0 ? 1 : size;
        if (place + step > most) break;
        if (!text_is_shown(bytes, words.len, place, size)) {
            put(text, "\xEF\xBF\xBD");
        } else if (size > 1) {
            core_buf_put(text, bytes + place, size);
        } else {
            put_sign(text, bytes[place]);
        }
        place += step;
    }
    put(text, place < words.len ? "...\"" : "\"");
}

static void put_part(core_buf_t *text, const marks_parts *parts) {
    if (parts->count == 0) {
        put(text, "no part named");
        return;
    }
    const marks_part *part = &parts->rows[0];
    if (parts->beside) put(text, "beside ");
    core_buf_put_str(text, part->name);
    if (part->kind.len == 0 && part->label.len == 0) return;
    put(text, " (");
    core_buf_put_str(text, part->kind);
    if (part->kind.len != 0 && part->label.len != 0) put(text, " ");
    if (part->label.len != 0) put_words(text, part->label, MARKS_LABEL_MAX);
    put(text, ")");
}

static void put_place(core_buf_t *text, const marks_mark *mark) {
    put(text, ", ");
    core_buf_put_u64(text, mark->width);
    put(text, " px wide, ");
    core_buf_put_u64(text, mark->place.across / TEXT_TENTH);
    put(text, " across ");
    core_buf_put_u64(text, mark->place.down / TEXT_TENTH);
    put(text, " down: the person wrote ");
}

bool marks_text(const marks_mark *mark, core_buf_t *text) {
    size_t start = core_buf_len(text);
    core_buf_put_u64(text, mark->number);
    put(text, ". ");
    core_buf_put_str(text, mark->screen);
    put(text, " / ");
    put_part(text, &mark->parts);
    put_place(text, mark);
    put_words(text, mark->text, MARKS_TEXT_MAX);
    if (!core_buf_overflow(text)) return true;
    core_buf_truncate(text, start);
    return false;
}
