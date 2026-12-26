#include "lib/ds/linematch/tests/linematch_kit.h"

#include <string.h>

static linematch_program program;
static linematch_memory memory;

linematch_rc linematch_kit_compile(core_str_t pattern, core_str_t kind) {
    linematch_options options = {.spelling = LINEMATCH_BASIC};
    for (size_t place = 0; place < kind.len; place++) {
        char sign = kind.ptr[place];
        options.spelling = sign == 'E' ? LINEMATCH_EXTENDED : options.spelling;
        options.spelling = sign == 'F' ? LINEMATCH_FIXED : options.spelling;
        options.ignore_case = options.ignore_case || sign == 'i';
        options.whole_word = options.whole_word || sign == 'w';
        options.whole_line = options.whole_line || sign == 'x';
    }
    return linematch_compile(pattern, &options, &program);
}

linematch_rc linematch_kit_read(const char *pattern, const char *kind) {
    return linematch_kit_compile(core_str_from_cstr(pattern), core_str_from_cstr(kind));
}

bool linematch_kit_find(core_str_t line, size_t from) {
    return linematch_find(&program, (linematch_line){line, from}, &memory);
}

static size_t behind_sign(core_str_t line, size_t place) {
    size_t next = place + 1u;
    while (next < line.len && ((unsigned char)line.ptr[next] & 0xC0u) == 0x80u) {
        next++;
    }
    return next;
}

bool linematch_kit_full(core_str_t line, uint32_t *begin, uint32_t *end) {
    size_t from = 0;
    while (linematch_kit_find(line, from)) {
        *begin = memory.found[0];
        *end = memory.found[1];
        if (*begin != *end) {
            return true;
        }
        from = behind_sign(line, *end);
    }
    return false;
}

static bool pair_is_sound(const uint32_t *pair) {
    if (pair[0] == linematch_none || pair[1] == linematch_none) {
        return pair[0] == pair[1];
    }
    return memory.found[0] <= pair[0] && pair[0] <= pair[1] && pair[1] <= memory.found[1];
}

bool linematch_kit_sound(size_t from, size_t length) {
    bool sound = memory.found[0] != linematch_none && memory.found[0] >= from && memory.found[1] <= length;
    for (size_t place = 0; place < LINEMATCH_MARKS; place += 2u) {
        sound = sound && pair_is_sound(&memory.found[place]);
    }
    return sound;
}

bool linematch_kit_empty(void) {
    static const linematch_program nothing;
    return memcmp(&program, &nothing, sizeof program) == 0;
}

const linematch_program *linematch_kit_program(void) {
    return &program;
}

const linematch_memory *linematch_kit_memory(void) {
    return &memory;
}
