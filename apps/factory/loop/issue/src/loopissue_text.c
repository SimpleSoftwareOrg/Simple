#include <stddef.h>
#include <string.h>

#include "apps/factory/loop/issue/loopissue.h"
#include "apps/factory/loop/read/looptext.h"
#include "lib/fmt/jutf8/jutf8.h"

enum {
    LOOPISSUE_LATIN_SIGNS = 0xC2,
    LOOPISSUE_SIGNS = 0xE2,
    LOOPISSUE_SIGNS_END = 0xB0,
    LOOPISSUE_FORMS = 0xEF,
    LOOPISSUE_FORM_SIGNS = 0xB8,
    LOOPISSUE_PICTURES = 0xF0,
    LOOPISSUE_PICTURE_SIGNS = 0x9F
};

static const char *const loopissue_marks[] = {"decision", "correction", "conditions"};

static bool loopissue_wide_sign(uint8_t first, uint8_t second) {
    if (first == LOOPISSUE_SIGNS) return second < LOOPISSUE_SIGNS_END;
    if (first == LOOPISSUE_FORMS) return second == LOOPISSUE_FORM_SIGNS;
    if (first == LOOPISSUE_PICTURES) return second == LOOPISSUE_PICTURE_SIGNS;
    return first == LOOPISSUE_LATIN_SIGNS;
}

static size_t loopissue_sign(core_str_t text) {
    const size_t step = text.len > 0 ? json_utf8_seq_len((const unsigned char *)text.ptr, text.len) : 0;
    if (step == 1u) return looptext_letter(text.ptr[0]) ? 0 : 1u;
    return step > 1u && loopissue_wide_sign((uint8_t)text.ptr[0], (uint8_t)text.ptr[1]) ? step : 0;
}

static size_t loopissue_mark(core_str_t text) {
    for (size_t index = 0; index < sizeof loopissue_marks / sizeof loopissue_marks[0]; index++) {
        const core_str_t mark = core_str_from_cstr(loopissue_marks[index]);
        if (text.len >= mark.len && looptext_same_blind(looptext_head(text, mark.len), mark)) return mark.len;
    }
    return 0;
}

static bool loopissue_begins_marked(core_str_t line) {
    size_t length = loopissue_sign(line);
    while (length > 0) {
        line = looptext_rest(line, length);
        length = loopissue_sign(line);
    }
    length = loopissue_mark(line);
    return length > 0 && (length == line.len || loopissue_sign(looptext_rest(line, length)) > 0);
}

static bool loopissue_in_brackets(core_str_t line) {
    for (size_t place = 0; place < line.len; place++) {
        const core_str_t rest = looptext_rest(line, place + 1u);
        const size_t length = line.ptr[place] == '(' ? loopissue_mark(rest) : 0;
        if (length > 0 && length < rest.len && rest.ptr[length] == ')') return true;
    }
    return false;
}

bool loopissue_is_decision(core_str_t comment) {
    core_str_t rest = core_str_trim(comment);
    core_str_t line;
    if (!looptext_line(&rest, &line)) return false;
    return loopissue_in_brackets(line) || loopissue_begins_marked(line);
}

void loopissue_put_text(const loopissue *issue, const loopconf *conf, core_buf_t *into) {
    looptext_put(into, "# ");
    core_buf_put_str(into, issue->title);
    looptext_put(into, "\n\n");
    core_buf_put_str(into, issue->body);
    core_buf_put_char(into, '\n');
    if (!loopconf_has(&conf->authors, issue->author)) return;
    for (uint32_t index = 0; index < issue->owns; index++) {
        if (!loopissue_is_decision(issue->own[index])) continue;
        looptext_put(into, "\n---\nA later comment of the same account:\n\n");
        core_buf_put_str(into, issue->own[index]);
        core_buf_put_char(into, '\n');
    }
}
