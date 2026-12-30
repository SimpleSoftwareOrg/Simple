#include "apps/factory/loop/loopcli.h"
#include "apps/factory/loop/loopsys.h"
#include "apps/factory/loop/src/loopsys_parts.h"

enum { LOOP_ORDER_WORD = 2, LOOP_FIRST_WORD };

extern char **environ;

static loopsys loop_system;
static loopwork loop_work;

static bool loop_lock(void *context) {
    loopsys *system = context;
    return loopsys_lock(system);
}

int main(int count, char **words) {
    const loopcli cli = {.work = &loop_work, .world = &loop_system.world, .lock = loop_lock, .context = &loop_system};
    loopcli_words more;
    loopcli_end end;
    loopsys_init(&loop_system, environ);
    if (loopsys_is_beside(count, words)) return loopsys_clear_here(&loop_system, words);
    if (count < LOOP_FIRST_WORD) {
        (void)loopcli_usage(&loop_system.world);
        return LOOPCLI_USAGE;
    }
    if (!loopsys_open(&loop_system, words[1])) {
        (void)loopsys_say(&loop_system, core_str_from_cstr("the folder cannot be opened\n"));
        return LOOPCLI_WRONG;
    }
    loopsys_catch_signals();
    more = (loopcli_words){.count = (uint32_t)(count - LOOP_FIRST_WORD), .word = (const char *const *)(words + LOOP_FIRST_WORD)};
    end = loopcli_run(&cli, words[LOOP_ORDER_WORD], &more);
    loopsys_close(&loop_system);
    return (int)end;
}
