#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/rootswap/src/rootswap_internal.h"

static void turn_round(rootswap *swap) {
    root_job left = swap->running;
    swap->running = swap->other;
    swap->other = left;
}

static int32_t start_shut(root_job *job, evhost_beside *resume) {
    job->memory->resume = resume;
    job->memory->shut = true;
    return root_start_drivers(job);
}

static void open_requests(rootswap *swap) {
    root_memory *memory = swap->running.memory;
    sock_take_over(&memory->sockets, &swap->parked);
    memory->shut = false;
    drvloop_shut(&memory->loop, false);
}

int32_t rootswap_back(rootswap *swap, bool wanted) {
    static char why[ROOTSWAP_SAID_BYTES];
    int32_t code;
    memcpy(why, swap->said, sizeof why);
    evhost_close(&swap->running.memory->host);
    swap->other.memory->guard = swap->running.memory->guard;
    turn_round(swap);
    code = start_shut(&swap->running, NULL);
    if (code != ROOT_GOING) return code;
    open_requests(swap);
    rootswap_say(swap, "back to the application before", false);
    rootswap_forget(swap, (rootswap_ended){.end = ROOTSWAP_BACK, .wanted = wanted, .sentence = why});
    return ROOT_GOING;
}

static void wait_for_ready(rootswap *swap) {
    root_crew crew = root_crew_of(&swap->running);
    swap->until_ms = rootswap_now(swap) + ROOTSWAP_READY_MS;
    swap->step = ROOTSWAP_OPENING;
    root_ready_begin(&crew);
    if (swap->running.memory->ready_said) rootswap_open(swap);
}

int32_t rootswap_switch(rootswap *swap) {
    root_memory *left = swap->running.memory;
    evhost_behind behind;
    if (evhost_beside_turn(&swap->beside, UINT64_MAX, &behind) != EVHOST_OK || behind.bytes > 0) {
        rootswap_say(swap, "the new application cannot read the event file: ", true);
        rootswap_refuse(swap, false);
        return ROOT_GOING;
    }
    memcpy(&swap->parked, &left->sockets, sizeof swap->parked);
    swap->other.memory->guard = left->guard;
    evhost_close(&left->host);
    turn_round(swap);
    if (start_shut(&swap->running, &swap->beside) != ROOT_GOING) return rootswap_back(swap, false);
    swap->running.memory->listening = left->listening;
    wait_for_ready(swap);
    return ROOT_GOING;
}

void rootswap_open(rootswap *swap) {
    root_crew crew = root_crew_of(&swap->running);
    core_buf_t line;
    open_requests(swap);
    root_line_open(&crew, &line);
    root_line_put(&line, "exchanged; requests waited ");
    core_buf_put_u64(&line, rootswap_now(swap) - swap->shut_ms);
    root_line_put(&line, " ms");
    root_line_say(&crew, &line, false);
    rootswap_forget(swap, (rootswap_ended){.end = ROOTSWAP_SWITCHED, .sentence = ""});
}
