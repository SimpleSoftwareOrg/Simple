#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/ds/shrun/src/shrun_internal.h"

static const char *const g_forbidden[] = {
    "IFS",
    "PATH",
    "PWD",
    "OLDPWD",
    "HOME",
    "RANDOM",
    "SECONDS",
    "LINENO",
    "UID",
    "EUID",
    "PPID",
    "GROUPS",
    "GLOBIGNORE",
    "SHELLOPTS",
    "POSIXLY_CORRECT",
    "LANG",
    "OPTIND",
    "DIRSTACK",
    "FUNCNAME",
    "SRANDOM",
    "HISTCMD",
};

static const char *const g_prefixes[] = {"BASH", "LC_", "EPOCH", "COMP_"};

bool shrun_value_forbidden(core_str_t name) {
    for (size_t index = 0; index < sizeof g_forbidden / sizeof g_forbidden[0]; index++) {
        if (core_str_eq(name, core_str_from_cstr(g_forbidden[index]))) return true;
    }
    for (size_t index = 0; index < sizeof g_prefixes / sizeof g_prefixes[0]; index++) {
        if (core_str_starts_with(name, core_str_from_cstr(g_prefixes[index]))) return true;
    }
    return false;
}

bool shrun_value_find(const shrun *run, core_str_t name, core_str_t *out) {
    for (size_t index = run->variable_count; index > 0; index--) {
        const shrun_variable *item = &run->variables[index - 1u];
        if (core_str_eq(item->name, name)) {
            *out = (core_str_t){item->length == 0 ? NULL : run->values + item->from, item->length};
            return true;
        }
    }
    return false;
}

static size_t total_bytes(const shrun *run) {
    size_t total = 0;
    for (size_t index = 0; index < run->variable_count; index++) {
        total += run->variables[index].name.len + run->variables[index].length;
    }
    return total;
}

static void remove_at(shrun *run, size_t target) {
    uint32_t from = run->variables[target].from;
    uint32_t length = run->variables[target].length;
    uint32_t end = from + length;
    if (length != 0) {
        memmove(run->values + from, run->values + end, run->value_bytes - end);
        shrun_spend(run, run->value_bytes - end);
        run->value_bytes -= length;
    }
    for (size_t index = target + 1u; index < run->variable_count; index++) {
        run->variables[index].from -= length;
        run->variables[index - 1u] = run->variables[index];
    }
    run->variable_count--;
}

static void replace_existing(shrun *run, core_str_t name) {
    for (size_t index = run->mark; index < run->variable_count; index++) {
        if (core_str_eq(run->variables[index].name, name)) {
            remove_at(run, index);
            return;
        }
    }
}

bool shrun_value_set(shrun *run, core_str_t name, core_str_t value) {
    if (shrun_value_forbidden(name)) return shrun_other(run);
    replace_existing(run, name);
    if (run->variable_count >= SHRUN_VARIABLES) return shrun_other(run);
    if (name.len > SHRUN_VALUES || value.len > SHRUN_VALUES - name.len) return shrun_other(run);
    if (total_bytes(run) > SHRUN_VALUES - name.len - value.len) return shrun_other(run);
    if (value.len != 0) memcpy(run->values + run->value_bytes, value.ptr, value.len);
    run->variables[run->variable_count] = (shrun_variable){
        .name = name,
        .from = run->value_bytes,
        .length = core_at_most_u32(value.len, SHRUN_VALUES),
    };
    run->value_bytes += core_at_most_u32(value.len, SHRUN_VALUES);
    run->variable_count++;
    return true;
}

void shrun_value_rewind(shrun *run, uint8_t mark) {
    run->variable_count = mark;
    if (mark == 0) {
        run->value_bytes = 0;
        return;
    }
    const shrun_variable *last = &run->variables[mark - 1u];
    run->value_bytes = last->from + last->length;
}
