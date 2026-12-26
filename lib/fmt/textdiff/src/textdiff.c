#include "lib/fmt/textdiff/textdiff.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/textdiff/src/textdiff_internal.h"

void textdiff_put_piece(textdiff_print *print, core_str_t piece) {
    print->pieces[print->piece_count] = piece;
    print->piece_count++;
}

static void put_words(textdiff *diff, const char *words) {
    textdiff_put_piece(&diff->print, core_str_from_cstr(words));
}

static bool has_byte(core_str_t text, char wanted) {
    return text.len != 0 && memchr(text.ptr, wanted, text.len) != NULL;
}

static bool is_good_name(core_str_t name) {
    return name.len != 0 && !has_byte(name, '\n') && !has_byte(name, '\0');
}

static textdiff_answer say_binary(textdiff *diff, const textdiff_ask *ask) {
    core_buf_t head;
    (void)core_buf_init(&head, diff->head, sizeof diff->head);
    core_buf_put_str(&head, core_str_from_cstr("binary, "));
    core_buf_put_u64(&head, ask->old_text.len);
    core_buf_put_str(&head, core_str_from_cstr(" bytes to "));
    core_buf_put_u64(&head, ask->new_text.len);
    core_buf_put_str(&head, core_str_from_cstr(" bytes\n"));
    textdiff_put_piece(&diff->print, core_buf_str(&head));
    return TEXTDIFF_BINARY;
}

static textdiff_answer say_changed(textdiff *diff, const textdiff_ask *ask) {
    textdiff_compare(diff);
    put_words(diff, "--- ");
    textdiff_put_piece(&diff->print, ask->old_name);
    put_words(diff, "\n+++ ");
    textdiff_put_piece(&diff->print, ask->new_name);
    put_words(diff, "\n");
    return TEXTDIFF_CHANGED;
}

static void clear(textdiff *diff) {
    diff->old_side.count = 0;
    diff->new_side.count = 0;
    diff->counts = (textdiff_counts){0};
    diff->print = (textdiff_print){0};
}

textdiff_answer textdiff_begin(textdiff *diff, const textdiff_ask *ask) {
    clear(diff);
    diff->print.around = textdiff_smaller(ask->around, TEXTDIFF_LINES_MOST);
    if (!is_good_name(ask->old_name) || !is_good_name(ask->new_name)) return TEXTDIFF_BAD_NAME;
    if (ask->old_text.len > TEXTDIFF_BYTES_MOST || ask->new_text.len > TEXTDIFF_BYTES_MOST) return TEXTDIFF_TOO_LONG;
    if (core_str_eq(ask->old_text, ask->new_text)) return TEXTDIFF_SAME;
    if (has_byte(ask->old_text, '\0') || has_byte(ask->new_text, '\0')) return say_binary(diff, ask);
    if (textdiff_split(&diff->old_side, ask->old_text) && textdiff_split(&diff->new_side, ask->new_text)) return say_changed(diff, ask);
    clear(diff);
    return TEXTDIFF_TOO_MANY_LINES;
}

static void put_line(textdiff *diff, const char *sign, core_str_t line) {
    put_words(diff, sign);
    textdiff_put_piece(&diff->print, line);
    if (line.ptr[line.len - 1u] != '\n') put_words(diff, "\n\\ No newline at end of file\n");
}

static bool fill(textdiff *diff) {
    textdiff_print *print = &diff->print;
    textdiff_spot *here = &print->here;
    print->piece_at = 0;
    print->piece_count = 0;
    if (here->old_line == print->end.old_line && here->new_line == print->end.new_line) return textdiff_open_hunk(diff);
    if (here->old_line < print->end.old_line && diff->old_side.changed[here->old_line]) {
        put_line(diff, "-", textdiff_line(&diff->old_side, here->old_line));
        here->old_line++;
    } else if (here->new_line < print->end.new_line && diff->new_side.changed[here->new_line]) {
        put_line(diff, "+", textdiff_line(&diff->new_side, here->new_line));
        here->new_line++;
    } else {
        put_line(diff, " ", textdiff_line(&diff->old_side, here->old_line));
        here->old_line++;
        here->new_line++;
    }
    return true;
}

bool textdiff_next(textdiff *diff, core_str_t *piece) {
    textdiff_print *print = &diff->print;
    if (print->piece_at == print->piece_count && !fill(diff)) return false;
    *piece = print->pieces[print->piece_at];
    print->piece_at++;
    return true;
}

textdiff_counts textdiff_stat(const textdiff *diff) {
    return diff->counts;
}
