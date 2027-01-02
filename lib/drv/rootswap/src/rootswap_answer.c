#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/roottimes/roottimes.h"
#include "lib/drv/rootswap/src/rootswap_internal.h"

enum { FIRST_TURNS = 2, KIB = 1024 };

static uint64_t first_answer(const rootswap *swap) {
    const uint64_t answered = swap->running.memory->sockets.answered_ms;
    return answered == 0 ? rootswap_now(swap) : answered;
}

static bool nobody_waits(const rootswap *swap) {
    drvloop *loop = &swap->running.memory->loop;
    uint32_t wait;
    drvloop_hurry(loop, false);
    wait = drvloop_wait_ms(loop);
    drvloop_hurry(loop, true);
    return wait > 0;
}

static void put_numbers(core_buf_t *line, const rootswap *swap, uint64_t waited_ms) {
    root_line_put(line, "; requests waited ");
    core_buf_put_u64(line, waited_ms);
    root_line_put(line, " ms");
    if (!swap->came_back) {
        root_line_put(line, ", tool rows waited for ");
        core_buf_put_u64(line, swap->rows_waited);
    }
    root_line_put(line, ", stack ");
    core_buf_put_u64(line, swap->stack_used / KIB);
    root_line_put(line, " KiB");
}

void rootswap_say_waited(rootswap *swap) {
    const root_crew crew = root_crew_of(&swap->running);
    const root_times_switch how = {.before = &swap->before, .waited_ms = first_answer(swap) - swap->shut_ms, .came_back = swap->came_back};
    core_buf_t line;
    root_line_open(&crew, &line);
    root_line_put(&line, swap->came_back ? "back to the application before" : "exchanged");
    put_numbers(&line, swap, how.waited_ms);
    root_line_say(&crew, &line, swap->came_back);
    root_times_switched(&crew, &how);
    memset(&swap->before, 0, sizeof swap->before);
    drvloop_hurry(&swap->running.memory->loop, false);
    drvloop_indoors(&swap->running.memory->loop, false);
    swap->step = ROOTSWAP_LOOKING;
}

void rootswap_answers(rootswap *swap) {
    swap->turns_open++;
    if (swap->running.memory->sockets.answered_ms == 0 && rootswap_now(swap) < swap->until_ms) {
        if (swap->turns_open < FIRST_TURNS || !nobody_waits(swap)) return;
    }
    rootswap_say_waited(swap);
}
