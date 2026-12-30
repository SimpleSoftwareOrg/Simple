#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/roottimes/roottimes.h"
#include "lib/drv/rootswap/src/rootswap_internal.h"

void rootswap_turn_round(rootswap *swap) {
    const root_job left = swap->running;
    const root_crew crew = root_crew_of(&left);
    root_times_end(&crew);
    swap->running = swap->other;
    swap->other = left;
}

static int32_t start_shut(rootswap *swap, evhost_beside *resume) {
    root_memory *memory = swap->running.memory;
    memory->resume = resume;
    memory->shut = true;
    memory->held = swap->ports.held;
    return root_start_drivers(&swap->running);
}

static void open_requests(rootswap *swap) {
    root_memory *memory = swap->running.memory;
    const root_crew crew = root_crew_of(&swap->running);
    sock_take_over(&memory->sockets, &swap->parked);
    root_ports_take(&crew, &swap->ports);
    memory->shut = false;
    drvloop_shut(&memory->loop, false);
    drvloop_indoors(&memory->loop, false);
}

int32_t rootswap_put_back(rootswap *swap, const rawfile_place *place, const rootswap_ended *how) {
    const rootswap_port *port = &swap->port;
    const rootswap_sight sight = rootswap_seen(swap);
    evhost_rc result = evhost_put_back(&swap->running.memory->hosting, place);
    if (result != EVHOST_OK) rootswap_say_why(swap, "what the new application wrote stays in the event file: ", result);
    if (port->settled(port->context, &sight, how)) return ROOT_GOING;
    rootswap_say(swap, "the answer to the order cannot be written");
    return ROOT_EXIT_FAILED;
}

int32_t rootswap_back(rootswap *swap, bool wanted) {
    static char why[ROOT_HEARD_BYTES];
    const root_crew failed = root_crew_of(&swap->running);
    const rootswap_ended how = {.end = ROOTSWAP_BACK, .wanted = wanted, .sentence = why};
    int32_t code;
    memcpy(why, swap->heard.text, sizeof why);
    root_ports_undo(&failed, swap->ports.held);
    evhost_close(&swap->running.memory->host);
    swap->other.memory->guard = swap->running.memory->guard;
    rootswap_turn_round(swap);
    code = rootswap_put_back(swap, &swap->place, &how);
    if (code == ROOT_GOING) code = start_shut(swap, NULL);
    if (code != ROOT_GOING) return code;
    open_requests(swap);
    rootswap_say(swap, "back to the application before");
    rootswap_forget(swap, how);
    return ROOT_GOING;
}

static int32_t wait_for_ready(rootswap *swap) {
    root_crew crew = root_crew_of(&swap->running);
    swap->until_ms = rootswap_now(swap) + ROOTSWAP_READY_MS;
    swap->step = ROOTSWAP_OPENING;
    swap->rows_changed = root_rows_changed(swap->running.memory);
    root_ready_begin(&crew);
    return swap->running.memory->ready_said ? rootswap_open(swap) : ROOT_GOING;
}

static bool hold_place(rootswap *swap) {
    const rootswap_port *port = &swap->port;
    const rootswap_sight sight = rootswap_seen(swap);
    swap->place = swap->beside.reader.place;
    return port->begins(port->context, &sight, &swap->place);
}

int32_t rootswap_switch(rootswap *swap) {
    root_memory *left = swap->running.memory;
    evhost_behind behind;
    if (evhost_beside_turn(&swap->beside, UINT64_MAX, &behind) != EVHOST_OK || behind.bytes > 0) {
        return rootswap_refuse_for(swap, "the new application cannot read the event file: ", swap->beside.report.result);
    }
    if (!hold_place(swap)) return rootswap_refuse_for(swap, "the answer to the order cannot be written", EVHOST_OK);
    memcpy(&swap->parked, &left->sockets, sizeof swap->parked);
    swap->ports = root_ports_left(left);
    swap->other.memory->guard = left->guard;
    evhost_close(&left->host);
    rootswap_turn_round(swap);
    if (start_shut(swap, &swap->beside) != ROOT_GOING) return rootswap_back(swap, false);
    swap->running.memory->listening = left->listening;
    return wait_for_ready(swap);
}

static void say_exchanged(const rootswap *swap) {
    root_crew crew = root_crew_of(&swap->running);
    core_buf_t line;
    root_line_open(&crew, &line);
    root_line_put(&line, "exchanged; requests waited ");
    core_buf_put_u64(&line, rootswap_now(swap) - swap->shut_ms);
    root_line_put(&line, " ms, tool rows changed ");
    core_buf_put_u64(&line, swap->rows_changed);
    root_line_say(&crew, &line, false);
}

int32_t rootswap_open(rootswap *swap) {
    const rootswap_port *port = &swap->port;
    const rootswap_ended how = {.end = ROOTSWAP_SWITCHED, .sentence = ""};
    const rootswap_sight sight = rootswap_seen(swap);
    if (!port->settled(port->context, &sight, &how)) {
        rootswap_say(swap, "the answer to the order cannot be written");
        return rootswap_back(swap, false);
    }
    open_requests(swap);
    say_exchanged(swap);
    rootswap_forget(swap, how);
    return ROOT_GOING;
}
