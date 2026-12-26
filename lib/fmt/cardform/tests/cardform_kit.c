#include "lib/fmt/cardform/tests/cardform_kit.h"

#include "lib/fmt/cardform/cardform_readme.h"

core_str_t cardform_kit_example(void) {
    core_str_t readme = {(const char *)cardform_readme, cardform_readme_len};
    core_str_t rest = {0};
    core_str_t text = {0};
    if (!core_str_split_once(readme, core_str_from_cstr("```\nanswer 1\n"), NULL, &rest)) return text;
    rest.ptr -= sizeof "answer 1\n" - 1u;
    rest.len += sizeof "answer 1\n" - 1u;
    (void)core_str_split_once(rest, core_str_from_cstr("```"), &text, NULL);
    return text;
}

core_str_t cardform_kit_changed(cardform_kit_text *into, const char *old, const char *new) {
    core_str_t head;
    core_str_t tail;
    (void)core_buf_init(&into->buf, into->room, sizeof into->room);
    if (core_str_split_once(cardform_kit_example(), core_str_from_cstr(old), &head, &tail)) {
        core_buf_put_str(&into->buf, head);
        core_buf_put_str(&into->buf, core_str_from_cstr(new));
        core_buf_put_str(&into->buf, tail);
    }
    return core_buf_str(&into->buf);
}

core_str_t cardform_kit_behind(cardform_kit_text *into, const char *cards) {
    (void)core_buf_init(&into->buf, into->room, sizeof into->room);
    core_buf_put_str(&into->buf, core_str_from_cstr("answer 1\nHello.\n"));
    core_buf_put_str(&into->buf, core_str_from_cstr(cards));
    return core_buf_str(&into->buf);
}

core_str_t cardform_kit_repeat(cardform_kit_text *into, const char *pattern, uint32_t count) {
    for (uint32_t number = 0; number < count; number++) core_buf_put_str(&into->buf, core_str_from_cstr(pattern));
    return core_buf_str(&into->buf);
}

static void put_difference(cardform_kit_text *into, uint32_t lines, uint32_t last) {
    (void)cardform_kit_repeat(into, "card difference\nbefore a\nafter b\nchange 1\n", 1);
    for (uint32_t line = 1; line <= lines; line++) {
        (void)cardform_kit_repeat(into, "same ", 1);
        (void)cardform_kit_repeat(into, "b", line == lines ? last : 256);
        (void)cardform_kit_repeat(into, "\n", 1);
    }
}

core_str_t cardform_kit_full(cardform_kit_text *into, uint32_t last) {
    (void)core_buf_init(&into->buf, into->room, sizeof into->room);
    (void)cardform_kit_repeat(into, "answer 1\n", 1);
    (void)cardform_kit_repeat(into, "a", 4096);
    (void)cardform_kit_repeat(into, "\n", 1);
    put_difference(into, 40, 256);
    put_difference(into, 7, last);
    return core_buf_str(&into->buf);
}
