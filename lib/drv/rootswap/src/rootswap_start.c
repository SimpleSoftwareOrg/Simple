#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootswap/src/rootswap_internal.h"

static int32_t leave_begun(rootswap *swap) {
    const rootswap_port *port = &swap->port;
    const root_crew crew = root_crew_of(&swap->running);
    rawfile_place place;
    if (!port->begun(port->context, &place)) return ROOT_GOING;
    root_hosting_prepare(&crew, swap->running.config->host);
    return rootswap_put_back(swap, &place, NULL);
}

static int32_t start_running(rootswap *swap) {
    root_job *job = &swap->running;
    root_crew crew;
    int32_t code = root_begin(job, &swap->words);
    if (code != ROOT_GOING) return code;
    crew = root_crew_of(job);
    code = root_wire(job);
    if (code == ROOT_GOING) code = root_places_open(&crew);
    if (code == ROOT_GOING) code = leave_begun(swap);
    return code == ROOT_GOING ? root_start_drivers(job) : code;
}

static bool cannot_read(const root_memory *memory) {
    evhost_rc result = memory->report.result;
    return result == EVHOST_LINKS || result == EVHOST_CATALOG || result == EVHOST_SYSTEMS || result == EVHOST_UNREAD;
}

static int32_t start_instead(rootswap *swap) {
    const rootswap_port *port = &swap->port;
    const root_config *config = NULL;
    int32_t code;
    if (!cannot_read(swap->running.memory) || !port->instead(port->context, &config)) return ROOT_EXIT_FAILED;
    rootswap_say(swap, "the application before cannot read what the ordered one wrote; the ordered one goes on");
    if (!rootswap_seat(swap, config)) return ROOT_EXIT_FAILED;
    rootswap_turn_round(swap);
    code = root_start_drivers(&swap->running);
    rootswap_drop_other(swap);
    return code;
}

int32_t rootswap_start(rootswap *swap) {
    int32_t code = start_running(swap);
    if (code == ROOT_EXIT_FAILED) code = start_instead(swap);
    return code == ROOT_GOING ? root_serve_begin(&swap->running) : code;
}
