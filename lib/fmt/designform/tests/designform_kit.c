#include "lib/fmt/designform/tests/designform_kit.h"

#include <string.h>

#include "lib/fmt/designform/designform_readme.h"

static const char *const kit_starts[DESIGNFORM_KINDS] = {
    [DESIGNFORM_DESIGN] = "form 1\nkind design\nname a\ngoal b\none person yes\nrisk low c\n",
    [DESIGNFORM_CARD] = "form 1\nkind card\nname a\ngoal b\n",
    [DESIGNFORM_SET] = "form 1\nkind set\nname a\ngoal b\n",
};

static core_str_t example_at(uint32_t number) {
    core_str_t rest = {(const char *)designform_readme, designform_readme_len};
    core_str_t text = {0};
    for (uint32_t place = 0; place < number; place++) {
        (void)core_str_split_once(rest, core_str_from_cstr("```\nform 1\n"), NULL, &rest);
        rest.ptr -= sizeof "form 1\n" - 1u;
        rest.len += sizeof "form 1\n" - 1u;
        (void)core_str_split_once(rest, core_str_from_cstr("```"), &text, &rest);
    }
    return text;
}

core_str_t kit_example(designform_kind kind) {
    return example_at(kind);
}

core_str_t designform_folders_example(void) {
    return example_at(DESIGNFORM_KINDS);
}

core_str_t kit_changed(kit_text *into, designform_kind kind, const char *old, const char *new) {
    core_str_t head;
    core_str_t tail;
    (void)core_buf_init(&into->buf, into->room, sizeof into->room);
    if (core_str_split_once(kit_example(kind), core_str_from_cstr(old), &head, &tail)) {
        core_buf_put_str(&into->buf, head);
        core_buf_put_str(&into->buf, core_str_from_cstr(new));
        core_buf_put_str(&into->buf, tail);
    }
    return core_buf_str(&into->buf);
}

void designform_start(kit_text *into, designform_kind kind) {
    (void)core_buf_init(&into->buf, into->room, sizeof into->room);
    core_buf_put_str(&into->buf, core_str_from_cstr(kit_starts[kind]));
}

void kit_repeat(kit_text *into, const char *pattern, uint32_t count) {
    for (uint32_t number = 1; number <= count; number++) {
        for (const char *sign = pattern; *sign != '\0'; sign++) {
            if (*sign == '#') core_buf_put_u64(&into->buf, number);
            else core_buf_put_char(&into->buf, *sign);
        }
    }
}
