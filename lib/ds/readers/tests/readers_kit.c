#include "lib/ds/readers/tests/readers_kit.h"

#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/ds/readers/readers.h"

enum { KIT_TEXT = 512, KIT_ROLES = 7 };

static char g_text[KIT_TEXT];

static const char *const kit_roles[KIT_ROLES] = {"none", "critic", "examples", "part", "whole", "both", "owner"};

readers_who readers_kit_author(void) {
    return (readers_who){.number = READERS_KIT_AUTHOR, .model = READERS_KIT_MODEL};
}

readers_change readers_kit_change(uint32_t modules) {
    return (readers_change){
        .author = readers_kit_author(),
        .modules = modules,
        .code_modules = 1,
        .behaviour = READERS_NO,
        .contract = READERS_NO,
        .expectation = READERS_NO,
        .money = READERS_NO,
        .sign_in = READERS_NO,
        .deleting = READERS_NO,
        .guards = READERS_GUARDS_UNTOUCHED,
    };
}

readers_word *readers_kit_word(readers_change *facts, uint32_t which) {
    readers_word *words[READERS_KIT_WORDS] = {
        &facts->behaviour, &facts->contract, &facts->expectation, &facts->money, &facts->sign_in, &facts->deleting,
    };
    return words[which % READERS_KIT_WORDS];
}

const char *readers_kit_told(const readers_answer *answer) {
    core_buf_t into;
    (void)core_buf_init(&into, g_text, sizeof g_text);
    for (uint32_t index = 0; index < answer->count; index++) {
        const readers_task *task = &answer->tasks[index];
        if (index > 0) core_buf_put_str(&into, core_str_from_cstr(", "));
        core_buf_put_str(&into, core_str_from_cstr(kit_roles[task->role % KIT_ROLES]));
        core_buf_put_char(&into, ' ');
        core_buf_put_u64(&into, task->first);
        core_buf_put_char(&into, '+');
        core_buf_put_u64(&into, task->count);
        if (task->other_model) core_buf_put_str(&into, core_str_from_cstr(" other"));
    }
    return core_buf_cstr(&into);
}
