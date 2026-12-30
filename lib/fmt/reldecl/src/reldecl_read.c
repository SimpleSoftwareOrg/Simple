#include <string.h>

#include "lib/fmt/reldecl/src/reldecl_internal.h"

static const uint32_t most_rows[RELDECL_WORDS] = {
    [RELDECL_CHANGE] = RELDECL_ROWS, [RELDECL_NEW] = RELDECL_ROWS,     [RELDECL_UNREAD] = RELDECL_ROWS, [RELDECL_TIME] = 1,
    [RELDECL_PERSON] = 1,            [RELDECL_PLACE] = RELDECL_PLACES, [RELDECL_SAYS] = 1,              [RELDECL_FIGURE] = RELDECL_FIGURES,
};

bool reldecl_admit(const reldecl *decl, uint32_t before, const reldecl_row *row, const reldecl_cursor *cursor) {
    uint32_t same = 0;
    bool twice = false;
    for (uint32_t place = 0; place < before; place++) {
        const reldecl_row *other = &decl->rows[place];
        if (other->word != row->word) continue;
        same++;
        if (row->word != RELDECL_CHANGE && core_str_eq(other->name, row->name)) twice = true;
    }
    if (before == RELDECL_ROWS || same == most_rows[row->word]) {
        return reldecl_refuse(cursor, RELDECL_TOO_MANY, core_str_from_cstr(reldecl_row_words.words[row->word]));
    }
    return !twice || reldecl_refuse(cursor, RELDECL_TWICE, row->name);
}

static bool next_line(reldecl_cursor *cursor, core_str_t *text) {
    cursor->line++;
    if (!core_str_split_once(*text, core_str_from_cstr("\n"), &cursor->rest, text)) {
        return reldecl_refuse(cursor, RELDECL_CUT, (core_str_t){0});
    }
    return reldecl_line_ok(cursor);
}

static bool add_row(reldecl_cursor *cursor, reldecl *decl) {
    reldecl_row row;
    if (!reldecl_read_row(cursor, &row) || !reldecl_admit(decl, decl->count, &row, cursor)) return false;
    decl->rows[decl->count] = row;
    decl->count++;
    return true;
}

static bool read_lines(reldecl_cursor *cursor, core_str_t text, reldecl *decl) {
    core_str_t rest = text;
    if (!next_line(cursor, &rest)) return false;
    if (!reldecl_same(cursor->rest, "reldecl 1")) return reldecl_refuse(cursor, RELDECL_BAD_VERSION, cursor->rest);
    while (next_line(cursor, &rest)) {
        if (reldecl_same(cursor->rest, "end")) return rest.len == 0 || reldecl_refuse(cursor, RELDECL_AFTER_END, (core_str_t){0});
        if (!add_row(cursor, decl)) return false;
    }
    return false;
}

bool reldecl_read(core_str_t text, reldecl *decl, reldecl_refusal *why) {
    reldecl_cursor cursor = {.why = why};
    if (decl != NULL) memset(decl, 0, sizeof *decl);
    if (why == NULL) return false;
    *why = (reldecl_refusal){0};
    if (decl == NULL || (text.ptr == NULL && text.len > 0)) return reldecl_refuse(&cursor, RELDECL_BAD_ARGUMENT, (core_str_t){0});
    if (text.len == 0 || text.len > RELDECL_BYTES) return reldecl_refuse(&cursor, RELDECL_BAD_SIZE, (core_str_t){0});
    if (read_lines(&cursor, text, decl)) return true;
    memset(decl, 0, sizeof *decl);
    return false;
}
