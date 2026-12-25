#include "lib/fmt/reldecl/tests/reldecl_kit.h"

void reldecl_kit_start(reldecl_kit_text *into) {
    (void)core_buf_init(&into->buf, into->room, sizeof into->room);
}

void reldecl_kit_put(reldecl_kit_text *into, const char *text) {
    core_buf_put_str(&into->buf, core_str_from_cstr(text));
}

void reldecl_kit_repeat(reldecl_kit_text *into, char sign, uint32_t count) {
    for (uint32_t number = 0; number < count; number++) core_buf_put_char(&into->buf, sign);
}

void reldecl_kit_numbered(reldecl_kit_text *into, const char *before, const char *behind, uint32_t count) {
    for (uint32_t number = 1; number <= count; number++) {
        reldecl_kit_put(into, before);
        core_buf_put_u64(&into->buf, number);
        reldecl_kit_put(into, behind);
    }
}

core_str_t reldecl_kit_rows(reldecl_kit_text *into, const char *rows) {
    reldecl_kit_start(into);
    reldecl_kit_put(into, "reldecl 1\n");
    reldecl_kit_put(into, rows);
    reldecl_kit_put(into, "\nend\n");
    return core_buf_str(&into->buf);
}

core_str_t reldecl_kit_swapped(reldecl_kit_text *into, const char *text, const char *old, const char *new) {
    core_str_t head;
    core_str_t tail;
    reldecl_kit_start(into);
    if (core_str_split_once(core_str_from_cstr(text), core_str_from_cstr(old), &head, &tail)) {
        core_buf_put_str(&into->buf, head);
        reldecl_kit_put(into, new);
        core_buf_put_str(&into->buf, tail);
    }
    return core_buf_str(&into->buf);
}

bool reldecl_kit_is(const reldecl_refusal *why, reldecl_reason reason, uint32_t line, const char *word) {
    return why->reason == reason && why->line == line && core_str_eq(why->word, core_str_from_cstr(word));
}
