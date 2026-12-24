#include "lib/ds/guardfiles/tests/guardfiles_kit.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/ds/guardfiles/guardfiles.h"

enum { LIST_BYTES = 2048 };

static guardfiles_space g_space;
static char g_list[LIST_BYTES];

guardfiles_answer guardfiles_kit_answers[GUARDFILES_KIT_ANSWERS];

guardfiles_file guardfiles_kit_file(const char *text) {
    guardfiles_file file = {.bytes = text, .there = text != NULL};
    while (text != NULL && text[file.size] != '\0') file.size++;
    return file;
}

guardfiles_change guardfiles_kit_change(const char *path, const char *before, const char *after) {
    return (guardfiles_change){core_str_from_cstr(path), guardfiles_kit_file(before), guardfiles_kit_file(after)};
}

guardfiles_answer guardfiles_kit_judge(const char *list, const guardfiles_change *changes, uint32_t count) {
    guardfiles_input input = {core_str_from_cstr(GUARDFILES_KIT_LIST), guardfiles_kit_file(list), changes, count};
    memset(&g_space, 0x5A, sizeof g_space);
    return guardfiles_judge(&g_space, &input, guardfiles_kit_answers);
}

guardfiles_answer guardfiles_kit_one(const char *way, guardfiles_file before, guardfiles_file after) {
    guardfiles_change change = {core_str_from_cstr("a/file"), before, after};
    core_buf_t list;
    core_buf_init(&list, g_list, sizeof g_list);
    core_buf_put_str(&list, core_str_from_cstr("a/file\t"));
    core_buf_put_str(&list, core_str_from_cstr(way));
    core_buf_put_char(&list, '\n');
    return guardfiles_kit_judge(core_buf_cstr(&list), &change, 1);
}

guardfiles_answer guardfiles_kit_run(const guardfiles_kit_case *one) {
    return guardfiles_kit_one(one->way, guardfiles_kit_file(one->before), guardfiles_kit_file(one->after));
}
