#include <string.h>

#include "lib/ds/shfind/src/shfind_internal.h"

static uint32_t uses_of(const shfind_run *run, core_str_t text) {
    size_t place = 0;
    uint32_t uses = shfind_has(run, SHFIND_WORD) ? SHFIND_USES_WORDS : 0;
    while (!shfind_has(run, SHFIND_FIXED) && place < text.len) uses |= shfind_next_sign(text, shfind_has(run, SHFIND_EXTENDED), &place).uses;
    return run->ripgrep ? uses & ~(uint32_t)SHFIND_USES_NAMES : uses;
}

static linematch_options options_of(const shfind_run *run) {
    linematch_spelling spelling = shfind_has(run, SHFIND_EXTENDED) ? LINEMATCH_EXTENDED : LINEMATCH_BASIC;
    return (linematch_options){.spelling = shfind_has(run, SHFIND_FIXED) ? LINEMATCH_FIXED : spelling,
        .ignore_case = shfind_has(run, SHFIND_FOLD),
        .whole_word = shfind_has(run, SHFIND_WORD),
        .whole_line = shfind_has(run, SHFIND_LINE)};
}

static bool is_known(const shfind_run *run, core_str_t text) {
    bool extended = shfind_has(run, SHFIND_EXTENDED);
    if (text.len != 0 && memchr(text.ptr, '\0', text.len) != NULL) return false;
    if (!shfind_is_sound(text)) return false;
    return shfind_has(run, SHFIND_FIXED) || shfind_syntax_ok(text, extended, run->ripgrep);
}

bool shfind_make_pattern(shfind_run *run) {
    shfind_pattern *pattern = &run->pattern;
    core_str_t text = {pattern->text, pattern->length};
    linematch_options options = options_of(run);
    if (!is_known(run, text)) return false;
    if (linematch_compile(text, &options, &pattern->program) != LINEMATCH_GOOD) return false;
    if (run->ripgrep ? pattern->program.backslash_in_set : pattern->program.digit_escape) return false;
    pattern->uses = uses_of(run, text);
    shfind_make_keys(run);
    return true;
}
