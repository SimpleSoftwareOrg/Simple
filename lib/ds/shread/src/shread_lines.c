#include <string.h>

#include "lib/ds/shread/src/shread_internal.h"

enum { NUMBERED = 1, NUMBER_WIDTH = 6, MARK_MOST = 6, MARK_SIGNS = sizeof "\\:" - 1 };

bool shread_nl_ready(shread_run *run) {
    if (run->letter == '\0') {
        run->letter = 't';
        return true;
    }
    run->letter = shread_begins(run->value, 'a') ? 'a' : 't';
    return shread_is(run->value, "a") || shread_is(run->value, "t");
}

static void open_next(shread_run *run) {
    shread_found found = SHREAD_FOUND;
    if (!shread_next(run, "-")) {
        run->finished = true;
        return;
    }
    found = shread_open(run);
    if (found != SHREAD_FOUND) shread_say(run, ": ", ": ", found);
}

static core_str_t line_piece(shread_run *run) {
    core_str_t piece = shread_share(run, run->source);
    const char *end = memchr(piece.ptr, '\n', piece.len);
    if (end != NULL) piece.len = (size_t)(end - piece.ptr) + 1u;
    run->in_line = end == NULL;
    shread_spend(run, piece.len);
    return piece;
}

static void put_piece(shread_run *run, core_str_t piece) {
    shread_put(run, piece);
    shread_advance(run, piece.len);
}

void shread_cat_step(shread_run *run) {
    if (!run->open) {
        open_next(run);
    } else if (run->source.len == 0) {
        run->open = false;
    } else if ((run->flags & NUMBERED) == 0) {
        put_piece(run, shread_share(run, run->source));
    } else {
        if (!run->in_line) {
            run->lines++;
            shread_put_number(run, run->lines, NUMBER_WIDTH);
            shread_put_word(run, "\t");
        }
        put_piece(run, line_piece(run));
    }
}

static bool is_page_mark(core_str_t rest) {
    size_t length = 0;
    while (length + 1u < rest.len && length < MARK_MOST && rest.ptr[length] == '\\' && rest.ptr[length + 1u] == ':') length += MARK_SIGNS;
    return length != 0 && (length == rest.len || rest.ptr[length] == '\n');
}

static void begin_line(shread_run *run) {
    if (is_page_mark(run->source)) {
        run->not_ours = true;
    } else if (run->letter == 't' && shread_begins(run->source, '\n')) {
        shread_put_word(run, "       ");
    } else {
        run->lines++;
        shread_put_number(run, run->lines, NUMBER_WIDTH);
        shread_put_word(run, "\t");
    }
}

void shread_nl_step(shread_run *run) {
    if (!run->open) {
        open_next(run);
    } else if (run->source.len == 0) {
        if (run->in_line) shread_put_word(run, "\n");
        run->in_line = false;
        run->open = false;
    } else {
        if (!run->in_line) begin_line(run);
        put_piece(run, line_piece(run));
    }
}
