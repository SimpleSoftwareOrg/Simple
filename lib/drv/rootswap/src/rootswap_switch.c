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

static void note_switch(const rootswap *swap, bool came_back) {
    const root_crew crew = root_crew_of(&swap->running);
    const root_times_switch how = {.before = &swap->other.memory->hosting, .waited_ms = rootswap_now(swap) - swap->shut_ms, .came_back = came_back};
    root_times_switched(&crew, &how);
}

static void put_waited(const rootswap *swap, core_buf_t *line) {
    root_line_put(line, "; requests waited ");
    core_buf_put_u64(line, rootswap_now(swap) - swap->shut_ms);
    root_line_put(line, " ms");
}

static void say_back(const rootswap *swap) {
    const root_crew crew = root_crew_of(&swap->running);
    core_buf_t line;
    root_line_open(&crew, &line);
    root_line_put(&line, "back to the application before");
    put_waited(swap, &line);
    root_line_say(&crew, &line, true);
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

static const char STRANGER[] = "what stands behind the place of the exchange is not from the new application; nothing is cut and nothing is served: ";
static const char UNSAVED[] = "what the new application wrote cannot be put aside; nothing is served: ";

static int32_t settle(rootswap *swap, const rootswap_ended *how) {
    const rootswap_port *port = &swap->port;
    const rootswap_sight sight = rootswap_seen(swap);
    if (port->settled(port->context, &sight, how)) return ROOT_GOING;
    swap->running.memory->disk_failed = true;
    rootswap_say(swap, "the answer to the order cannot be written; the program ends before anybody is answered");
    return ROOT_EXIT_HOST;
}

int32_t rootswap_put_back(rootswap *swap, const rootswap_ended *how) {
    const rootswap_port *port = &swap->port;
    const root_crew crew = root_crew_of(&swap->running);
    evhost_left left;
    evhost_rc result;
    if (!port->begun(port->context, &left)) return ROOT_GOING;
    result = evhost_put_back(&swap->running.memory->hosting, &left);
    if (result == EVHOST_OK) return settle(swap, how);
    rootswap_say_why(swap, result == EVHOST_STRANGER ? STRANGER : UNSAVED, result);
    if (result == EVHOST_POISONED) return root_poisoned(&crew);
    swap->is_strange = result == EVHOST_STRANGER;
    swap->running.memory->disk_failed = !swap->is_strange;
    return result == EVHOST_STRANGER ? ROOT_EXIT_FAILED : ROOT_EXIT_HOST;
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
    code = rootswap_put_back(swap, &how);
    if (code == ROOT_GOING) code = start_shut(swap, NULL);
    if (code != ROOT_GOING) return code;
    open_requests(swap);
    say_back(swap);
    note_switch(swap, true);
    rootswap_forget(swap, how);
    return ROOT_GOING;
}

static int32_t wait_for_ready(rootswap *swap) {
    root_crew crew = root_crew_of(&swap->running);
    swap->until_ms = rootswap_now(swap) + ROOTSWAP_READY_MS;
    swap->step = ROOTSWAP_OPENING;
    swap->rows_waited = root_rows_missing(swap->running.memory);
    root_ready_begin(&crew);
    return swap->rows_waited == 0 ? rootswap_open(swap) : ROOT_GOING;
}

static bool hold_place(rootswap *swap) {
    const rootswap_port *port = &swap->port;
    const rootswap_sight sight = rootswap_seen(swap);
    return port->begins(port->context, &sight, &swap->beside.reader.place);
}

static int32_t give_up_place(rootswap *swap, const char *sentence) {
    const rootswap_ended how = {.end = ROOTSWAP_REFUSED, .sentence = sentence};
    int32_t code = settle(swap, &how);
    return code == ROOT_GOING ? rootswap_refuse_for(swap, sentence, EVHOST_OK) : code;
}

static int32_t open_new(rootswap *swap) {
    root_memory *left = swap->running.memory;
    int32_t code;
    memcpy(&swap->parked, &left->sockets, sizeof swap->parked);
    swap->ports = root_ports_left(left);
    swap->other.memory->guard = left->guard;
    evhost_close(&left->host);
    rootswap_turn_round(swap);
    code = start_shut(swap, &swap->beside);
    if (code == ROOT_GOING) swap->running.memory->listening = left->listening;
    return code;
}

int32_t rootswap_switch(rootswap *swap) {
    evhost_behind behind;
    int32_t code;
    if (evhost_beside_turn(&swap->beside, UINT64_MAX, &behind) != EVHOST_OK || behind.bytes > 0) {
        return rootswap_refuse_for(swap, "the new application cannot read the event file: ", swap->beside.report.result);
    }
    if (!hold_place(swap)) return give_up_place(swap, "the place of the exchange cannot be written");
    if (evhost_written_late(&swap->running.memory->host)) return give_up_place(swap, "the old application would write behind the place of the exchange");
    code = open_new(swap);
    if (code == ROOT_GOING) return wait_for_ready(swap);
    return code == ROOT_EXIT_OK ? code : rootswap_back(swap, false);
}

static void say_exchanged(const rootswap *swap) {
    root_crew crew = root_crew_of(&swap->running);
    core_buf_t line;
    root_line_open(&crew, &line);
    root_line_put(&line, "exchanged");
    put_waited(swap, &line);
    root_line_put(&line, ", tool rows waited for ");
    core_buf_put_u64(&line, swap->rows_waited);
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
    note_switch(swap, false);
    rootswap_forget(swap, how);
    return ROOT_GOING;
}
