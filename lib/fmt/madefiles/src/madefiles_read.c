#include <stddef.h>
#include <string.h>

#include "lib/fmt/madefiles/src/madefiles_internal.h"

enum { FIRST_TARGET_SIGN = 0x21, LAST_TARGET_SIGN = 0x7E };

static bool row_path_ok(core_str_t path) {
    if (madefiles_is_folder(path)) path.len--;
    return madefiles_path_ok(path);
}

static bool target_ok(core_str_t target) {
    if (target.len == 0 || target.len > MADEFILES_TARGET_MOST) return false;
    if (target.ptr[0] == '-' && target.len != 1) return false;
    for (size_t index = 0; index < target.len; index++) {
        unsigned char byte = (unsigned char)target.ptr[index];
        if (byte < FIRST_TARGET_SIGN || byte > LAST_TARGET_SIGN) return false;
    }
    return true;
}

static bool is_known(const madefiles_table *table, core_str_t path) {
    for (uint32_t index = 0; index < table->count; index++) {
        if (core_str_eq(table->rows[index].path, path)) return true;
    }
    return false;
}

static madefiles_fault take_line(madefiles_table *table, core_str_t *rest) {
    core_str_t line;
    madefiles_row row;
    if (table->count == MADEFILES_LINES) return MADEFILES_TOO_MANY;
    if (!core_str_split_once(*rest, core_str_from_cstr("\n"), &line, rest)) return MADEFILES_CUT;
    if (!core_str_split_once(line, core_str_from_cstr("\t"), &row.path, &row.target)) return MADEFILES_NO_TAB;
    if (!row_path_ok(row.path)) return MADEFILES_BAD_PATH;
    if (!target_ok(row.target)) return MADEFILES_BAD_TARGET;
    if (is_known(table, row.path)) return MADEFILES_TWICE;
    table->rows[table->count] = row;
    table->count++;
    return MADEFILES_GOOD;
}

madefiles_refusal madefiles_read(core_str_t text, madefiles_table *table) {
    core_str_t rest = text;
    memset(table, 0, sizeof *table);
    while (rest.len != 0) {
        madefiles_fault fault = take_line(table, &rest);
        if (fault != MADEFILES_GOOD) {
            madefiles_refusal refusal = {fault, table->count + 1u};
            memset(table, 0, sizeof *table);
            return refusal;
        }
    }
    return (madefiles_refusal){MADEFILES_GOOD, 0};
}
