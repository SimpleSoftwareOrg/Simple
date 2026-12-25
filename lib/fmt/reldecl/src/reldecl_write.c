#include "lib/fmt/reldecl/src/reldecl_internal.h"

static void put_word(core_buf_t *into, const char *word) {
    core_buf_put_str(into, core_str_from_cstr(word));
}

static bool put_part(core_buf_t *into, core_str_t part) {
    if (part.ptr == NULL || part.len == 0 || core_str_find(part, core_str_from_cstr(" ")) != CORE_NPOS) return false;
    core_buf_put_char(into, ' ');
    core_buf_put_str(into, part);
    return true;
}

static bool put_choice(core_buf_t *into, reldecl_choice from, uint32_t place) {
    if (place == 0 || place >= from.count) return false;
    put_word(into, from.words[place]);
    return true;
}

static bool put_wheres(core_buf_t *into, const reldecl_row *row) {
    if (row->where_count > RELDECL_WHERES) return false;
    for (uint32_t place = 0; place < row->where_count; place++) {
        put_word(into, " where");
        if (!put_part(into, row->wheres[place].field)) return false;
        core_buf_put_char(into, '=');
        reldecl_put_number(into, (reldecl_number){.value = row->wheres[place].value});
    }
    return true;
}

static bool put_range(core_buf_t *into, const reldecl_row *row) {
    bool share = row->range == RELDECL_RANGE_SHARE;
    if (!share && row->range != RELDECL_RANGE_NUMBER) return false;
    put_word(into, " from ");
    reldecl_put_number(into, (reldecl_number){.value = row->low, .share = share, .sign = true});
    put_word(into, " to ");
    reldecl_put_number(into, (reldecl_number){.value = row->high, .share = share, .sign = true});
    if (!share) return true;
    put_word(into, " of");
    return put_part(into, row->share_of);
}

static bool put_change(core_buf_t *into, const reldecl_row *row) {
    if (!put_part(into, row->name) || !put_part(into, row->field) || !put_wheres(into, row)) return false;
    if (row->range != RELDECL_RANGE_ANY) return put_range(into, row);
    put_word(into, " any");
    return true;
}

static bool put_figure(core_buf_t *into, const reldecl_row *row) {
    if (!put_part(into, row->name)) return false;
    core_buf_put_char(into, ' ');
    if (!put_choice(into, reldecl_unit_words, row->unit)) return false;
    put_word(into, " worse ");
    if (!put_choice(into, reldecl_worse_words, row->worse)) return false;
    put_word(into, " alarm ");
    reldecl_put_number(into, (reldecl_number){.value = row->alarm, .share = row->unit == RELDECL_UNIT_SHARE});
    return true;
}

static bool put_parts(core_buf_t *into, const reldecl_row *row) {
    switch (row->word) {
    case RELDECL_CHANGE: return put_change(into, row);
    case RELDECL_FIGURE: return put_figure(into, row);
    case RELDECL_TIME:
        core_buf_put_char(into, ' ');
        core_buf_put_u64(into, row->times);
        core_buf_put_char(into, 'x');
        return true;
    case RELDECL_PERSON:
    case RELDECL_SAYS:
        put_word(into, row->word == RELDECL_PERSON ? " no " : " ");
        core_buf_put_str(into, row->text);
        return true;
    default: return put_part(into, row->name);
    }
}

static bool put_row(core_buf_t *into, const reldecl *decl, uint32_t place) {
    size_t start = core_buf_len(into);
    reldecl_refusal why;
    reldecl_row back;
    const reldecl_row *row = &decl->rows[place];
    if (!put_choice(into, reldecl_row_words, row->word) || !put_parts(into, row) || core_buf_overflow(into)) return false;
    core_str_t line = core_buf_str(into);
    reldecl_cursor cursor = {.rest = {line.ptr + start, line.len - start}, .why = &why};
    if (!reldecl_line_ok(&cursor) || !reldecl_read_row(&cursor, &back)) return false;
    core_buf_put_char(into, '\n');
    return reldecl_admit(decl, place, &back, &cursor);
}

static bool put_rows(core_buf_t *into, const reldecl *decl) {
    size_t start = core_buf_len(into);
    put_word(into, "reldecl 1\n");
    for (uint32_t place = 0; place < decl->count; place++) {
        if (!put_row(into, decl, place)) return false;
    }
    put_word(into, "end\n");
    return !core_buf_overflow(into) && core_buf_len(into) - start <= RELDECL_BYTES;
}

bool reldecl_write(const reldecl *decl, core_buf_t *into) {
    if (decl == NULL || into == NULL || core_buf_overflow(into) || decl->count > RELDECL_ROWS) return false;
    core_buf_t before = *into;
    if (put_rows(into, decl)) return true;
    core_buf_truncate(into, core_buf_len(&before));
    *into = before;
    return false;
}
