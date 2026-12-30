#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "lib/fmt/textdiff/src/textdiff_internal.h"
#include "lib/fmt/textdiff/textdiff.h"

enum { HEADING_BYTES = 80 };

static bool is_end(const textdiff *diff, const textdiff_spot *spot) {
    return spot->old_line == diff->old_side.count && spot->new_line == diff->new_side.count;
}

static void skip_same(const textdiff *diff, textdiff_spot *spot) {
    const textdiff_side *old_side = &diff->old_side;
    const textdiff_side *new_side = &diff->new_side;
    while (spot->old_line < old_side->count && spot->new_line < new_side->count) {
        if (old_side->changed[spot->old_line] || new_side->changed[spot->new_line]) return;
        spot->old_line++;
        spot->new_line++;
    }
}

static void skip_change(const textdiff *diff, textdiff_spot *spot) {
    while (spot->old_line < diff->old_side.count && diff->old_side.changed[spot->old_line]) spot->old_line++;
    while (spot->new_line < diff->new_side.count && diff->new_side.changed[spot->new_line]) spot->new_line++;
}

enum { CONTEXT_SIDES = 2 };

static textdiff_spot hunk_end(const textdiff *diff, textdiff_spot spot) {
    for (;;) {
        textdiff_spot after;
        uint32_t gap;
        skip_change(diff, &spot);
        after = spot;
        skip_same(diff, &after);
        gap = after.old_line - spot.old_line;
        if (is_end(diff, &after) || gap > CONTEXT_SIDES * diff->print.around) {
            gap = textdiff_smaller(gap, diff->print.around);
            return (textdiff_spot){spot.old_line + gap, spot.new_line + gap};
        }
        spot = after;
    }
}

static bool begins_a_heading(core_str_t line) {
    unsigned char first = (unsigned char)line.ptr[0];
    return (first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z') || first == '_' || first == '$';
}

static void find_heading(textdiff *diff) {
    textdiff_print *print = &diff->print;
    uint32_t looked = print->looked;
    print->looked = print->here.old_line;
    for (uint32_t line = print->here.old_line; line > looked; line--) {
        if (!begins_a_heading(textdiff_line(&diff->old_side, line - 1u))) continue;
        print->heading = line;
        return;
    }
}

static bool is_blank(char letter) {
    return letter == ' ' || letter == '\t' || letter == '\r' || letter == '\n';
}

static core_str_t whole_letters(core_str_t text) {
    size_t good = 0;
    while (good < text.len) {
        size_t length = json_utf8_seq_len((const unsigned char *)text.ptr + good, text.len - good);
        if (length == 0) break;
        good += length;
    }
    return (core_str_t){.ptr = text.ptr, .len = good};
}

static void put_heading(textdiff *diff, core_buf_t *head) {
    core_str_t line;
    find_heading(diff);
    if (diff->print.heading == 0) return;
    line = textdiff_line(&diff->old_side, diff->print.heading - 1u);
    if (line.len > HEADING_BYTES) line.len = HEADING_BYTES;
    while (line.len > 0 && is_blank(line.ptr[line.len - 1u])) line.len--;
    core_buf_put_char(head, ' ');
    core_buf_put_str(head, whole_letters(line));
}

static void put_range(core_buf_t *head, uint32_t first, uint32_t end) {
    uint32_t count = end - first;
    core_buf_put_u64(head, count != 0 ? first + 1u : first);
    if (count == 1) return;
    core_buf_put_char(head, ',');
    core_buf_put_u64(head, count);
}

static void put_head(textdiff *diff) {
    const textdiff_print *print = &diff->print;
    core_buf_t head;
    CORE_BUF_START(&head, diff->head);
    core_buf_put_str(&head, core_str_from_cstr("@@ -"));
    put_range(&head, print->here.old_line, print->end.old_line);
    core_buf_put_str(&head, core_str_from_cstr(" +"));
    put_range(&head, print->here.new_line, print->end.new_line);
    core_buf_put_str(&head, core_str_from_cstr(" @@"));
    put_heading(diff, &head);
    core_buf_put_char(&head, '\n');
    textdiff_put_piece(&diff->print, core_buf_str(&head));
}

bool textdiff_open_hunk(textdiff *diff) {
    textdiff_print *print = &diff->print;
    textdiff_spot change = print->here;
    uint32_t lead;
    skip_same(diff, &change);
    if (is_end(diff, &change)) return false;
    lead = textdiff_smaller(change.old_line - print->here.old_line, print->around);
    print->end = hunk_end(diff, change);
    print->here = (textdiff_spot){change.old_line - lead, change.new_line - lead};
    put_head(diff);
    return true;
}
