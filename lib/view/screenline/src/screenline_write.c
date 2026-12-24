#include <stddef.h>

#include "lib/view/screenline/src/screenline_internal.h"

static void sline_put_word(core_buf_t *text, core_str_t word) {
    if (word.len == 0) return;
    core_buf_put_char(text, ' ');
    core_buf_put_str(text, word);
}

static void sline_put_place(core_buf_t *text, const screenline *line) {
    if (line->side == SCREENLINE_NOWHERE) return;
    sline_put_word(text, core_str_from_cstr(line->side == SCREENLINE_TOP ? "top" : "bottom"));
    sline_put_word(text, line->target);
}

static void sline_put_count(core_buf_t *text, uint32_t number) {
    core_buf_put_char(text, ' ');
    core_buf_put_u64(text, number);
}

static void sline_compose(core_buf_t *text, const screenline *line) {
    core_buf_put_str(text, screenline_word_text(line->word));
    sline_put_word(text, line->name);
    if (line->word == SCREENLINE_MOVE || line->word == SCREENLINE_ADD) sline_put_place(text, line);
    sline_put_word(text, line->key);
    sline_put_word(text, line->value);
    if (line->word == SCREENLINE_ADOPT || line->word == SCREENLINE_ROWS) sline_put_count(text, line->number);
    sline_put_word(text, line->words);
}

static bool sline_same_line(const screenline *wanted, const screenline *read) {
    bool heads = wanted->word == read->word && wanted->side == read->side && wanted->number == read->number;
    bool names = core_str_eq(wanted->name, read->name) && core_str_eq(wanted->target, read->target);
    bool rest = core_str_eq(wanted->key, read->key) && core_str_eq(wanted->value, read->value);
    return heads && names && rest && core_str_eq(wanted->words, read->words);
}

bool screenline_write(const screenline_limits *limits, const screenline *line, core_buf_t *text) {
    screenline read;
    size_t before = core_buf_len(text);
    if (core_buf_overflow(text)) return false;
    sline_compose(text, line);
    core_str_t all = core_buf_str(text);
    core_str_t written = {all.ptr + before, all.len - before};
    bool good = !core_buf_overflow(text) && screenline_read(limits, written, &read) == SCREENREASON_NONE;
    good = good && sline_same_line(line, &read);
    if (!good) core_buf_truncate(text, before);
    return good;
}
