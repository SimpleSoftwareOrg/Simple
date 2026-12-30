#include <string.h>

#include "lib/ds/shread/src/shread_internal.h"

enum { PAIR_BYTES = 2 };

static core_str_t without_slashes(core_str_t name) {
    while (name.len > 1 && name.ptr[name.len - 1u] == '/') name.len--;
    return name;
}

core_str_t shread_base(core_str_t name) {
    name = without_slashes(name);
    size_t from = name.len;
    if (name.len < PAIR_BYTES) return name;
    while (from != 0 && name.ptr[from - 1u] != '/') from--;
    return (core_str_t){name.ptr + from, name.len - from};
}

static core_str_t folder_of(core_str_t name) {
    name = without_slashes(name);
    while (name.len != 0 && name.ptr[name.len - 1u] != '/') name.len--;
    return name.len == 0 ? core_str_from_cstr(".") : without_slashes(name);
}

static size_t operand_count(const shread_run *run) {
    shread_operands operands = {.index = 1};
    core_str_t word = {0};
    while (shread_operand(run, &operands, &word)) continue;
    return operands.given;
}

enum { NAME_ALONE = 1, NAME_AND_ENDING = 2, WORD_BEHIND_FIRST = 2 };

bool shread_base_ready(shread_run *run) {
    size_t count = operand_count(run);
    for (size_t index = WORD_BEHIND_FIRST; index < run->call.count; index++) {
        if (shread_is(run->call.words[index], "--")) return false;
    }
    return count == NAME_ALONE || count == NAME_AND_ENDING;
}

void shread_base_step(shread_run *run) {
    core_str_t name = {0};
    core_str_t ending = {0};
    bool has_ending = shread_operand(run, &run->operands, &name) && shread_operand(run, &run->operands, &ending);
    name = shread_base(name);
    if (has_ending && name.len > ending.len && core_str_eq((core_str_t){name.ptr + (name.len - ending.len), ending.len}, ending)) name.len -= ending.len;
    shread_put(run, name);
    shread_put_word(run, "\n");
    run->finished = true;
}

bool shread_folder_ready(shread_run *run) {
    return operand_count(run) != 0;
}

void shread_folder_step(shread_run *run) {
    if (!shread_operand(run, &run->operands, &run->name)) {
        run->finished = true;
        return;
    }
    shread_put(run, folder_of(run->name));
    shread_put_word(run, "\n");
}

bool shread_place_ready(shread_run *run) {
    return run->call.count == 1 && run->call.place.len != 0;
}

void shread_place_step(shread_run *run) {
    shread_put(run, run->call.place);
    shread_put_word(run, "\n");
    run->finished = true;
}

bool shread_stat_ready(shread_run *run) {
    core_str_t format = run->value;
    if (run->letter != 'c' || operand_count(run) == 0) return false;
    for (size_t index = 0; index < format.len; index++) {
        if (format.ptr[index] != '%') continue;
        index++;
        if (index == format.len || (format.ptr[index] != 's' && format.ptr[index] != 'n' && format.ptr[index] != '%')) return false;
    }
    return true;
}

static void put_format(shread_run *run) {
    core_str_t rest = shread_behind(run->value, run->mark);
    const char *sign = rest.len == 0 ? NULL : memchr(rest.ptr, '%', rest.len);
    if (sign == NULL) {
        shread_put(run, rest);
        shread_put_word(run, "\n");
        run->open = false;
        return;
    }
    size_t plain = (size_t)(sign - rest.ptr);
    shread_put(run, (core_str_t){rest.ptr, plain});
    if (sign[1] == 's') shread_put_number(run, shread_size(run->spot.row), 0);
    if (sign[1] == 'n') shread_put(run, run->name);
    if (sign[1] == '%') shread_put_word(run, "%");
    run->mark += plain + SHREAD_FORMAT_SIGN;
}

void shread_stat_step(shread_run *run) {
    if (run->open) {
        put_format(run);
        return;
    }
    if (!shread_operand(run, &run->operands, &run->name)) {
        run->finished = true;
        return;
    }
    run->mark = 0;
    run->open = true;
    shread_found found = shread_is(run->name, "-") ? SHREAD_OUTSIDE : shread_resolve(run, run->name, false, &run->spot);
    if (found == SHREAD_FOUND) return;
    run->open = false;
    shread_say(run, ": cannot statx '", "': ", found);
}
