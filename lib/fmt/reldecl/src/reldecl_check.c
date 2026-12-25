#include "lib/fmt/reldecl/src/reldecl_internal.h"

static bool has_kind(const reldecl_names *names, core_str_t kind) {
    for (uint32_t place = 0; place < names->count; place++) {
        if (core_str_eq(names->rows[place].kind, kind)) return true;
    }
    return false;
}

static const reldecl_name *find_field(const reldecl_names *names, core_str_t kind, core_str_t field) {
    for (uint32_t place = 0; place < names->count; place++) {
        const reldecl_name *name = &names->rows[place];
        if (core_str_eq(name->kind, kind) && core_str_eq(name->field, field)) return name;
    }
    return NULL;
}

static reldecl_reason look_in_inputs(const reldecl_names *names, core_str_t field) {
    reldecl_reason found = RELDECL_UNKNOWN_FIELD;
    for (uint32_t place = 0; place < names->count; place++) {
        const reldecl_name *name = &names->rows[place];
        if (!name->input || !core_str_eq(name->field, field)) continue;
        if (!name->text) return RELDECL_OK;
        found = RELDECL_NOT_A_NUMBER;
    }
    return found;
}

static reldecl_reason check_number(const reldecl_names *names, core_str_t kind, core_str_t field) {
    const reldecl_name *own = find_field(names, kind, field);
    if (own == NULL) return look_in_inputs(names, field);
    return own->text ? RELDECL_NOT_A_NUMBER : RELDECL_OK;
}

static reldecl_reason check_changed(const reldecl_names *names, const reldecl_row *row) {
    const reldecl_name *changed = find_field(names, row->name, row->field);
    if (changed == NULL) return RELDECL_UNKNOWN_FIELD;
    if (changed->text) return row->range == RELDECL_RANGE_ANY ? RELDECL_OK : RELDECL_NOT_A_NUMBER;
    return row->range == RELDECL_RANGE_ANY ? RELDECL_NOT_A_TEXT : RELDECL_OK;
}

static reldecl_reason check_change(const reldecl_names *names, const reldecl_row *row, core_str_t *word) {
    *word = row->field;
    reldecl_reason reason = check_changed(names, row);
    for (uint32_t place = 0; reason == RELDECL_OK && place < row->where_count; place++) {
        *word = row->wheres[place].field;
        reason = check_number(names, row->name, *word);
    }
    if (reason != RELDECL_OK || row->range != RELDECL_RANGE_SHARE) return reason;
    *word = row->share_of;
    return check_number(names, row->name, *word);
}

static reldecl_reason check_row(const reldecl_names *names, const reldecl_row *row, core_str_t *word) {
    if (row->word != RELDECL_CHANGE && row->word != RELDECL_NEW && row->word != RELDECL_UNREAD) return RELDECL_OK;
    *word = row->name;
    if (!has_kind(names, row->name)) return RELDECL_UNKNOWN_KIND;
    return row->word == RELDECL_CHANGE ? check_change(names, row, word) : RELDECL_OK;
}

bool reldecl_check(const reldecl *decl, const reldecl_names *names, reldecl_refusal *why) {
    if (why == NULL) return false;
    *why = (reldecl_refusal){.reason = RELDECL_BAD_ARGUMENT};
    if (decl == NULL || names == NULL || (names->rows == NULL && names->count > 0)) return false;
    for (uint32_t place = 0; place < decl->count; place++) {
        core_str_t word = {0};
        reldecl_reason reason = check_row(names, &decl->rows[place], &word);
        *why = (reldecl_refusal){reason, decl->rows[place].line, word};
        if (reason != RELDECL_OK) return false;
    }
    *why = (reldecl_refusal){0};
    return true;
}
