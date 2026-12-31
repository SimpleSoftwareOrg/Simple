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
    swap->owes_wipe = true;
}

static void give_way(rootswap *swap) {
    root_memory *left = swap->running.memory;
    evhost_close(&left->host);
    root_wipe_drivers(left);
    swap->signin.is_due = true;
    swap->other.memory->guard = left->guard;
    rootswap_turn_round(swap);
}

static int32_t start_shut(rootswap *swap, evhost_beside *resume) {
    root_memory *memory = swap->running.memory;
    memory->resume = resume;
    memory->shut = true;
    memory->held = swap->ports.held;
    return root_start_drivers(&swap->running);
}

void rootswap_let_in(rootswap *swap) {
    root_memory *memory = swap->running.memory;
    memory->shut = false;
    drvloop_shut(&memory->loop, false);
    drvloop_indoors(&memory->loop, false);
    drvloop_hurry(&memory->loop, true);
    swap->turns_open = 0;
    swap->until_ms = rootswap_now(swap) + ROOTSWAP_ANSWER_MS;
    swap->step = ROOTSWAP_ANSWERING;
}

static void take_over_lines(rootswap *swap, const root_crew *crew) {
    if (!swap->ports.held.line) return;
    if (crew->memory->pageline.server.config.host != NULL) {
        root_line_restore(crew->memory, &swap->parked_line);
    } else {
        root_line_close_all(crew, &swap->parked_line);
    }
}

static void take_over(rootswap *swap, const rootswap_ended *how) {
    root_memory *memory = swap->running.memory;
    const root_crew crew = root_crew_of(&swap->running);
    sock_take_over(&memory->sockets, &swap->parked);
    take_over_lines(swap, &crew);
    root_ports_take(&crew, &swap->ports);
    swap->before = swap->other.memory->hosting;
    swap->came_back = how->end != ROOTSWAP_SWITCHED;
    rootswap_forget(swap, *how);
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

int32_t rootswap_finish_back(rootswap *swap) {
    const rootswap_ended how = swap->back_how;
    int32_t code = rootswap_put_back(swap, &how);
    swap->back_how = (rootswap_ended){0};
    if (code == ROOT_GOING) code = start_shut(swap, NULL);
    if (code != ROOT_GOING) return code;
    take_over(swap, &how);
    memset(swap->back_why, 0, sizeof swap->back_why);
    swap->until_ms = rootswap_now(swap) + ROOTSWAP_READY_MS;
    swap->step = ROOTSWAP_RETURNING;
    if (!rootswap_signin_misses(swap)) rootswap_let_in(swap);
    return ROOT_GOING;
}

static int32_t back_with(rootswap *swap, bool wanted, bool unblamed, const char *sentence) {
    const root_crew failed = root_crew_of(&swap->running);
    bool began = false;
    const bool waits = unblamed && rootswap_retry_fail(rootswap_retry_of(swap), rootswap_now(swap), &began);
    rootswap_copy_text(swap->back_why, sizeof swap->back_why, sentence);
    swap->back_how = (rootswap_ended){.end = waits ? ROOTSWAP_AT_START : ROOTSWAP_BACK,
                                      .wanted = wanted,
                                      .unblamed = unblamed && !waits,
                                      .sentence = swap->back_why};
    if (waits) rootswap_say_waits(swap, sentence, EVHOST_OK);
    else if (unblamed && began) rootswap_say(swap, sentence);
    root_ports_undo(&failed, swap->ports.held);
    give_way(swap);
    swap->step = ROOTSWAP_RESTORING;
    return ROOT_GOING;
}

int32_t rootswap_back(rootswap *swap, bool wanted) {
    return back_with(swap, wanted, false, swap->heard.text);
}

static int32_t wait_for_ready(rootswap *swap) {
    root_crew crew = root_crew_of(&swap->running);
    swap->until_ms = rootswap_now(swap) + ROOTSWAP_READY_MS;
    swap->step = ROOTSWAP_OPENING;
    swap->rows_waited = root_rows_missing(swap->running.memory);
    root_ready_begin(&crew);
    return swap->rows_waited == 0 && !rootswap_signin_misses(swap) ? rootswap_open(swap) : ROOT_GOING;
}

static bool hold_place(rootswap *swap) {
    const rootswap_port *port = &swap->port;
    const rootswap_sight sight = rootswap_seen(swap);
    return port->begins(port->context, &sight, &swap->beside.reader.place);
}

static int32_t give_up_place(rootswap *swap, const char *sentence, bool unblamed) {
    bool began = false;
    const bool waits = unblamed && rootswap_retry_fail(rootswap_retry_of(swap), rootswap_now(swap), &began);
    const rootswap_ended how = {.end = waits ? ROOTSWAP_AT_START : ROOTSWAP_REFUSED, .unblamed = unblamed && !waits, .sentence = sentence};
    int32_t code = settle(swap, &how);
    if (code != ROOT_GOING) return code;
    if (waits) rootswap_say_waits(swap, sentence, EVHOST_OK);
    else if (!unblamed || began) rootswap_say(swap, sentence);
    rootswap_shut(swap, false);
    drvloop_hurry(&swap->running.memory->loop, false);
    rootswap_forget(swap, how);
    return ROOT_GOING;
}

static void park_and_give_way(rootswap *swap) {
    root_memory *left = swap->running.memory;
    memcpy(&swap->parked, &left->sockets, sizeof swap->parked);
    root_line_park(left, &swap->parked_line);
    swap->ports = root_ports_left(left);
    give_way(swap);
    swap->step = ROOTSWAP_STARTING;
}

int32_t rootswap_start_new(rootswap *swap) {
    const int32_t code = start_shut(swap, &swap->beside);
    if (code == ROOT_GOING) {
        swap->running.memory->listening = swap->other.memory->listening;
        return wait_for_ready(swap);
    }
    if (code == ROOT_EXIT_OK || rootswap_is_outside(swap->running.memory)) return code;
    return rootswap_back(swap, false);
}

static int32_t tail_failed(rootswap *swap, evhost_rc result) {
    if (result == EVHOST_POISONED || !rootswap_is_disk_rc(result)) return rootswap_fold_failed(swap, result);
    rootswap_shut(swap, false);
    drvloop_hurry(&swap->running.memory->loop, false);
    return rootswap_fold_failed(swap, result);
}

int32_t rootswap_switch(rootswap *swap) {
    evhost_behind behind;
    const evhost_rc result = evhost_beside_turn(&swap->beside, UINT64_MAX, &behind);
    if (result != EVHOST_OK) return tail_failed(swap, result);
    if (behind.bytes > 0) return rootswap_refuse_for(swap, "the new application cannot read the event file: ", EVHOST_OK);
    if (!hold_place(swap)) return give_up_place(swap, "the place of the exchange cannot be written", true);
    if (evhost_written_late(&swap->running.memory->host)) {
        return give_up_place(swap, "the old application would write behind the place of the exchange", false);
    }
    park_and_give_way(swap);
    return ROOT_GOING;
}

int32_t rootswap_open(rootswap *swap) {
    const rootswap_port *port = &swap->port;
    const rootswap_ended how = {.end = ROOTSWAP_SWITCHED, .sentence = rootswap_signin_unproven(swap)};
    const rootswap_sight sight = rootswap_seen(swap);
    if (!port->settled(port->context, &sight, &how)) return back_with(swap, false, true, "the answer to the order cannot be written");
    rootswap_retry_recovered(swap);
    take_over(swap, &how);
    rootswap_let_in(swap);
    return ROOT_GOING;
}
