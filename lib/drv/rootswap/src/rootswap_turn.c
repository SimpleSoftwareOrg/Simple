#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootserve/rootserve.h"
#include "lib/drv/rootswap/src/rootswap_internal.h"

static drvloop *loop_of(const rootswap *swap) {
    return &swap->running.memory->loop;
}

static void look(rootswap *swap) {
    const rootswap_port *port = &swap->port;
    const root_config *config = NULL;
    const rootswap_sight sight = rootswap_seen(swap);
    rootswap_found found = port->look(port->context, &sight, &config);
    drvloop_hurry(loop_of(swap), found != ROOTSWAP_NOTHING);
    if (found != ROOTSWAP_FOUND) return;
    swap->other.config = config;
    swap->ordered_ms = sight.now_ms;
    swap->step = ROOTSWAP_SEATING;
}

static bool begin_to_fold(rootswap *swap) {
    const uint64_t now = rootswap_now(swap);
    swap->again_ms = now;
    swap->give_up_ms = now + ROOTSWAP_GIVE_UP_MS;
    return rootswap_folds(swap);
}

static int32_t prepare(rootswap *swap) {
    const bool is_seating = swap->step == ROOTSWAP_SEATING;
    swap->step = is_seating ? ROOTSWAP_BEGINNING : ROOTSWAP_FOLDING;
    if (is_seating ? !rootswap_seat(swap, swap->other.config) : !begin_to_fold(swap)) rootswap_refuse(swap, false);
    return ROOT_GOING;
}

static int32_t drain(rootswap *swap) {
    uint64_t now = rootswap_now(swap);
    if (root_rests(swap->running.memory) && evhost_seal(&swap->running.memory->host)) return rootswap_switch(swap);
    if (now < swap->until_ms) return ROOT_GOING;
    rootswap_shut(swap, false);
    swap->again_ms = now + ROOTSWAP_AGAIN_MS;
    swap->step = ROOTSWAP_FOLDING;
    return ROOT_GOING;
}

static int32_t begin_drain(rootswap *swap) {
    uint64_t now = rootswap_now(swap);
    rootswap_shut(swap, true);
    swap->shut_ms = now;
    swap->until_ms = now + ROOTSWAP_DRAIN_MS;
    swap->step = ROOTSWAP_DRAINING;
    return drain(swap);
}

static bool reads_back_long(const rootswap *swap) {
    const rawfile_reader *reader = &swap->beside.reader;
    const uint64_t cost = reader->opened.records * EVHOST_FOLD_RECORD_COST + reader->start * EVHOST_FOLD_BYTE_COST;
    return cost > swap->read_back_most && evlink_reads_back(&swap->beside.folding.links);
}

static drv_patience patience_of(const rootswap *swap, uint64_t now) {
    const uint64_t waited = now > swap->ordered_ms ? now - swap->ordered_ms : 0;
    if (waited >= ROOTSWAP_UPLOADS_MS) return DRV_WAITS_FOR_NO_UPLOAD;
    if (waited >= ROOTSWAP_ANSWERS_MS) return DRV_WAITS_FOR_NO_ANSWER;
    return waited >= ROOTSWAP_REQUESTS_MS ? DRV_WAITS_FOR_NO_REQUEST : DRV_WAITS;
}

static bool is_quiet(rootswap *swap, uint64_t now) {
    root_memory *memory = swap->running.memory;
    const drv_patience patience = patience_of(swap, now);
    if (!root_calm(memory, patience)) return false;
    if (patience != DRV_WAITS) drvloop_let_go(&memory->loop, patience);
    return root_calm(memory, DRV_WAITS);
}

static int32_t fold(rootswap *swap) {
    uint64_t now = rootswap_now(swap);
    evhost_behind behind;
    if (evhost_beside_turn(&swap->beside, ROOTSWAP_FOLD_COST, &behind) != EVHOST_OK) {
        return rootswap_refuse_for(swap, "the new application cannot read the event file: ", swap->beside.report.result);
    }
    if (now >= swap->give_up_ms) return rootswap_refuse_for(swap, "no quiet moment for the new application", EVHOST_OK);
    drvloop_hurry(loop_of(swap), behind.bytes > 0);
    if (behind.bytes == 0 && reads_back_long(swap)) {
        rootswap_leave_to_a_start(swap);
        return ROOT_GOING;
    }
    return behind.bytes == 0 && now >= swap->again_ms && is_quiet(swap, now) ? begin_drain(swap) : ROOT_GOING;
}

static bool is_wanted_back(const rootswap *swap) {
    const rootswap_port *port = &swap->port;
    const rootswap_sight sight = rootswap_seen(swap);
    return port->wants_back(port->context, &sight);
}

static int32_t back_without_rows(rootswap *swap) {
    const root_crew crew = root_crew_of(&swap->running);
    root_ready_say_late(&crew, ROOTSWAP_READY_MS);
    return rootswap_back(swap, false);
}

static int32_t wait_for_ready(rootswap *swap) {
    if (root_rows_missing(swap->running.memory) == 0) return rootswap_open(swap);
    if (is_wanted_back(swap)) return rootswap_back(swap, true);
    return rootswap_now(swap) < swap->until_ms ? ROOT_GOING : back_without_rows(swap);
}

static int32_t fold_or_drain(rootswap *swap) {
    if (is_wanted_back(swap)) {
        rootswap_refuse(swap, true);
        return ROOT_GOING;
    }
    if (swap->step == ROOTSWAP_DRAINING) return drain(swap);
    return swap->step == ROOTSWAP_FOLDING ? fold(swap) : prepare(swap);
}

static int32_t one_turn(rootswap *swap) {
    int32_t code = root_turn(&swap->running);
    if (code != ROOT_GOING) return code == ROOT_EXIT_OK || swap->step != ROOTSWAP_OPENING ? code : rootswap_back(swap, false);
    if (swap->step == ROOTSWAP_LOOKING) {
        look(swap);
        return ROOT_GOING;
    }
    return swap->step == ROOTSWAP_OPENING ? wait_for_ready(swap) : fold_or_drain(swap);
}

static int32_t gives_up(rootswap *swap) {
    const rootswap_port *port = &swap->port;
    const rootswap_sight sight = rootswap_seen(swap);
    return swap->running.memory->locked && !swap->is_strange && port->gives_up(port->context, &sight) ? ROOT_EXIT_AGAIN : ROOT_EXIT_FAILED;
}

int32_t rootswap_ended_with(rootswap *swap, int32_t code) {
    const rootswap_port *port = &swap->port;
    const rootswap_sight sight = rootswap_seen(swap);
    const root_memory *memory = swap->running.memory;
    const bool is_outside = memory->outside_failed || memory->disk_failed;
    if (code == ROOT_GOING) return code;
    if (code == ROOT_EXIT_FAILED && !is_outside) return gives_up(swap);
    if (code != ROOT_EXIT_OK && !is_outside) return code;
    if (!port->stopped(port->context, &sight)) rootswap_say(swap, "the answer to the order cannot be written");
    return code == ROOT_EXIT_FAILED ? ROOT_EXIT_AGAIN : code;
}

int32_t rootswap_turn(rootswap *swap) {
    return rootswap_ended_with(swap, one_turn(swap));
}
