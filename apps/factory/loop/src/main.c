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
    if (count < LOOP_FIRST_WORD) return (int)loopcli_usage(&loop_system.world);
    if (!loopsys_catch_signals()) return (int)loopcli_trouble(&cli, "the signals cannot be caught");
    if (!loopsys_open(&loop_system, words[1])) return (int)loopcli_trouble(&cli, "the folder cannot be opened");
    more = (loopcli_words){.count = (uint32_t)(count - LOOP_FIRST_WORD), .word = (const char *const *)(words + LOOP_FIRST_WORD)};
    end = loopcli_run(&cli, words[LOOP_ORDER_WORD], &more);
    loopsys_close(&loop_system);
    return (int)end;
}
