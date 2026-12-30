#include <stddef.h>

#include "tools/whatships/tests/whatships_kit.h"

enum { TEXT = 65536, DIGEST_DIGITS = 64 };

static char texts[2][TEXT];
static char written[TEXT];
static whatships_shot shots[2];
static whatships_change change;

static void put_row(core_buf_t *text, core_str_t row) {
    const bool has_digest = !core_str_starts_with(row, core_str_from_cstr("room "));
    core_buf_put_str(text, row);
    for (uint32_t index = 1; has_digest && index < DIGEST_DIGITS; index++) core_buf_put_char(text, row.ptr[row.len - 1u]);
    core_buf_put_char(text, '\n');
}

core_str_t whatships_kit_text(uint32_t place, const char *rows) {
    core_str_t rest = core_str_from_cstr(rows);
    core_str_t row;
    core_buf_t text;
    if (!core_buf_init(&text, texts[place], TEXT)) return (core_str_t){NULL, 0};
    core_buf_put_str(&text, core_str_from_cstr("ships 1 0123456789012345678901234567890123456789\n"));
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &row, &rest)) put_row(&text, row);
    core_buf_put_str(&text, core_str_from_cstr("end\n"));
    return core_buf_str(&text);
}

static bool read_both(whatships_walk *walk, const char *before, const char *after) {
    *walk = (whatships_walk){.before = &shots[0], .after = &shots[1]};
    return whatships_read(whatships_kit_text(0, before), &shots[0]) == 0 && whatships_read(whatships_kit_text(1, after), &shots[1]) == 0;
}

const whatships_change *whatships_kit_change(const char *before, const char *after) {
    whatships_walk walk;
    return read_both(&walk, before, after) && whatships_next(&walk, &change) ? &change : NULL;
}

int whatships_kit_answer(const char *before, const char *after, const whatships_limits *limits, const char **words) {
    whatships_walk walk;
    core_buf_t text;
    *words = "refused";
    if (!read_both(&walk, before, after) || !core_buf_init(&text, written, TEXT)) return -1;
    *words = written;
    return whatships_show(&walk, limits, &change, &text);
}

const char *whatships_kit_written(const char *before, const char *after) {
    const char *words;
    return whatships_kit_answer(before, after, NULL, &words) == WHATSHIPS_FINE ? words : "refused";
}
