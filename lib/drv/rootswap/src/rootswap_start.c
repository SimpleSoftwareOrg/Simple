#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootswap/src/rootswap_internal.h"
#include "lib/io/posix_own/posix_own.h"

static int32_t leave_begun(rootswap *swap) {
    const root_crew crew = root_crew_of(&swap->running);
    root_hosting_prepare(&crew, swap->running.config->host);
    return rootswap_put_back(swap, NULL);
}

static void count_start(rootswap *swap) {
    const rootswap_port *port = &swap->port;
    const rootswap_sight sight = rootswap_seen(swap);
    if (!port->starts(port->context, &sight)) rootswap_say(swap, "this start cannot be counted, the program goes on");
}

static int32_t open_and_count(rootswap *swap) {
    const root_crew crew = root_crew_of(&swap->running);
    const int32_t code = root_places_open(&crew);
    if (code == ROOT_GOING) count_start(swap);
    return code;
}

static int32_t start_running(rootswap *swap) {
    root_job *job = &swap->running;
    const int32_t begun = root_begin(job, &swap->words);
    int32_t code;
    if (job->memory->args.dir == NULL) return begun;
    code = open_and_count(swap);
    if (begun != ROOT_GOING) return begun;
    if (code == ROOT_GOING) code = root_wire(job);
    if (code == ROOT_GOING) code = leave_begun(swap);
    return code == ROOT_GOING ? root_start_drivers(job) : code;
}

static bool cannot_read(const root_memory *memory) {
    evhost_rc result = memory->report.result;
    return result == EVHOST_LINKS || result == EVHOST_CATALOG || result == EVHOST_SYSTEMS || result == EVHOST_UNREAD;
}

static bool is_its_own_fault(const rootswap *swap) {
    const root_memory *memory = swap->running.memory;
    return memory->locked && !memory->outside_failed && !memory->disk_failed && !swap->is_strange;
}

static int32_t start_instead(rootswap *swap) {
    const rootswap_port *port = &swap->port;
    const root_config *config = NULL;
    const bool only_reading = cannot_read(swap->running.memory);
    int32_t code;
    if (!is_its_own_fault(swap) || !port->instead(port->context, &config)) return ROOT_EXIT_FAILED;
    if (only_reading) rootswap_say(swap, "the application before cannot read what the ordered one wrote; the ordered one goes on");
    else rootswap_say(swap, "the application before cannot start; another one goes on");
    count_start(swap);
    evhost_close(&swap->running.memory->host);
    if (!rootswap_seat(swap, config)) return ROOT_EXIT_FAILED;
    rootswap_turn_round(swap);
    pown_wipe();
    code = rootswap_put_back(swap, NULL);
    if (code == ROOT_GOING) code = root_start_drivers(&swap->running);
    rootswap_drop_other(swap);
    return code;
}

int32_t rootswap_start(rootswap *swap) {
    int32_t code = start_running(swap);
    if (code == ROOT_EXIT_FAILED) code = start_instead(swap);
    if (code == ROOT_GOING) code = root_serve_begin(&swap->running);
    return rootswap_ended_with(swap, code);
}
