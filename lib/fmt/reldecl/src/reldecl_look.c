#include "lib/fmt/reldecl/src/reldecl_internal.h"

const reldecl_row *reldecl_next(const reldecl *decl, reldecl_word word, const reldecl_row *after) {
    for (const reldecl_row *row = after == NULL ? decl->rows : after + 1; row < decl->rows + decl->count; row++) {
        if (row->word == word) return row;
    }
    return NULL;
}

uint32_t reldecl_times(const reldecl *decl) {
    const reldecl_row *row = reldecl_next(decl, RELDECL_TIME, NULL);
    return row == NULL ? RELDECL_TIMES : row->times;
}

uint32_t reldecl_anys(const reldecl *decl) {
    uint32_t anys = 0;
    const reldecl_row *row = reldecl_next(decl, RELDECL_CHANGE, NULL);
    for (; row != NULL; row = reldecl_next(decl, RELDECL_CHANGE, row)) {
        if (row->range == RELDECL_RANGE_ANY) anys++;
    }
    return anys;
}

core_str_t reldecl_person_no(const reldecl *decl) {
    const reldecl_row *row = reldecl_next(decl, RELDECL_PERSON, NULL);
    return row == NULL ? (core_str_t){0} : row->text;
}
