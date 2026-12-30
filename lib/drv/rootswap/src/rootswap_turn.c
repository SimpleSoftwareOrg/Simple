#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootserve/rootserve.h"
#include "lib/drv/rootswap/src/rootswap_internal.h"

static drvloop *loop_of(const rootswap *swap) {
    return &swap->running.memory->loop;
}

static rootswap_found look_apart(rootswap *swap, const rootswap_sight *sight, const root_config **config) {
    const rootswap_port *port = &swap->port;
    rootswap_found found;
    if (swap->is_beside) rootswap_part_ways(swap);
    found = port->look(port->context, sight, config);
    swap->is_beside = found != ROOTSWAP_NOTHING;
    if (swap->is_beside) rootswap_part_ways(swap);
    return found;
}

static void look(rootswap *swap) {
    const root_config *config = NULL;
    const rootswap_sight sight = rootswap_seen(swap);
    const rootswap_found found = look_apart(swap, &sight, &config);
    drvloop_hurry(loop_of(swap), found != ROOTSWAP_NOTHING);
    if (found != ROOTSWAP_FOUND) return;
    swap->other.config = config;
    swap->ordered_ms = sight.now_ms;
    swap->step = ROOTSWAP_SEATING;
}

static bool begin_to_fold(rootswap *swap) {
    const uint64_t now = rootswap_now(swap);
    swap->again_ms = now;
    swap->retry_ms = 0;
    swap->signin.is_held = false;
    swap->signin.is_unproven = false;
    swap->signin.is_due = false;
    swap->signin.asks_in_vain = 0;
    swap->signin.next_ms = 0;
    swap->give_up_ms = now + ROOTSWAP_GIVE_UP_MS;
    return rootswap_folds(swap);
}

static int32_t prepare_seat(rootswap *swap, uint64_t now) {
    if (rootswap_seat(swap, swap->other.config)) {
        swap->step = ROOTSWAP_BEGINNING;
        return ROOT_GOING;
    }
    if (!rootswap_is_outside(swap->other.memory)) rootswap_refuse(swap, false);
    else swap->retry_ms = now + ROOTSWAP_AGAIN_MS;
    return ROOT_GOING;
}

static int32_t prepare_fold(rootswap *swap) {
    evhost_rc result;
    if (begin_to_fold(swap)) {
        swap->step = ROOTSWAP_FOLDING;
        return ROOT_GOING;
    }
    result = swap->beside.report.result;
    if (result == EVHOST_POISONED) return rootswap_poisoned(swap);
    if (rootswap_is_disk_rc(result)) return rootswap_disk_wait(swap, result);
    rootswap_refuse(swap, false);
    return ROOT_GOING;
}

static int32_t prepare(rootswap *swap) {
    const uint64_t now = rootswap_now(swap);
    if (now < swap->retry_ms) return ROOT_GOING;
    swap->retry_ms = 0;
    return swap->step == ROOTSWAP_SEATING ? prepare_seat(swap, now) : prepare_fold(swap);
}

static int32_t drain(rootswap *swap) {
    uint64_t now = rootswap_now(swap);
    if (now - swap->ordered_ms >= ROOTSWAP_REQUESTS_MS && now > swap->shut_ms) drvloop_let_go(&swap->running.memory->loop);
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

static const char LONG_LOOK[] = "a new system has old records to look through; it is taken at the next start of the program";
static const char NOT_WHOLE[] = "an answer that was kept is missing and is rebuilt by a start; it is taken at the next start of the program";
static const char SILENT[] = "the sign-in service gave no good answer";
static const char NO_QUIET[] = "no quiet moment for the new application";

static bool answers_are_whole(const rootswap *swap) {
    const root_crew crew = root_crew_of(&swap->other);
    return root_kept_whole(&crew, &swap->beside.folding.plan, &swap->running.memory->stores);
}

static int32_t begin_when_all_is_there(rootswap *swap) {
    if (!rootswap_signin_answers(swap)) {
        const bool goes_on = swap->signin.asks_in_vain < ROOTSWAP_SIGNIN_ASKS;
        return goes_on ? ROOT_GOING : rootswap_refuse_for(swap, SILENT, EVHOST_OK);
    }
    if (answers_are_whole(swap)) return begin_drain(swap);
    rootswap_leave_to_a_start(swap, NOT_WHOLE);
    return ROOT_GOING;
}

static bool is_quiet(const rootswap *swap, uint64_t now) {
    return now - swap->ordered_ms >= ROOTSWAP_REQUESTS_MS || root_calm(swap->running.memory);
}

static int32_t fold_failed(rootswap *swap, evhost_rc result) {
    if (result == EVHOST_POISONED) return rootswap_poisoned(swap);
    if (rootswap_is_disk_rc(result)) return rootswap_disk_wait(swap, result);
    return rootswap_refuse_for(swap, "the new application cannot read the event file: ", result);
}

static int32_t fold(rootswap *swap) {
    uint64_t now = rootswap_now(swap);
    evhost_behind behind;
    if (now < swap->retry_ms) return ROOT_GOING;
    if (evhost_beside_turn(&swap->beside, ROOTSWAP_FOLD_COST, &behind) != EVHOST_OK) {
        return fold_failed(swap, swap->beside.report.result);
    }
    swap->retry_ms = 0;
    if (now >= swap->give_up_ms) return rootswap_refuse_for(swap, NO_QUIET, EVHOST_OK);
    drvloop_hurry(loop_of(swap), behind.bytes > 0);
    if (behind.bytes == 0 && reads_back_long(swap)) {
        rootswap_leave_to_a_start(swap, LONG_LOOK);
        return ROOT_GOING;
    }
    if (behind.bytes > 0 || now < swap->again_ms || !is_quiet(swap, now)) return ROOT_GOING;
    return begin_when_all_is_there(swap);
}

static bool is_wanted_back(const rootswap *swap) {
    const rootswap_port *port = &swap->port;
    const rootswap_sight sight = rootswap_seen(swap);
    return port->wants_back(port->context, &sight);
}

static int32_t back_without_rows(rootswap *swap) {
    const root_crew crew = root_crew_of(&swap->running);
    if (swap->running.memory->low_space) {
        swap->running.memory->disk_failed = true;
        rootswap_say(swap, "low disk space prevented the new application from getting ready");
        return ROOT_EXIT_HOST;
    }
    if (rootswap_signin_misses(swap)) rootswap_say(swap, "the new application has no sign-in keys 1 s after its start");
    else root_ready_say_late(&crew, ROOTSWAP_READY_MS);
    return rootswap_back(swap, false);
}

static int32_t wait_for_ready(rootswap *swap) {
    if (root_rows_missing(swap->running.memory) == 0 && !rootswap_signin_misses(swap)) return rootswap_open(swap);
    if (is_wanted_back(swap)) return rootswap_back(swap, true);
    return rootswap_now(swap) < swap->until_ms ? ROOT_GOING : back_without_rows(swap);
}

static void return_with_keys(rootswap *swap) {
    const bool misses = rootswap_signin_misses(swap);
    if (misses && rootswap_now(swap) < swap->until_ms) return;
    if (misses) rootswap_say(swap, "the application before has no sign-in keys yet; who asks now may be refused");
    rootswap_let_in(swap);
}

static int32_t fold_or_drain(rootswap *swap) {
    if (is_wanted_back(swap)) {
        rootswap_refuse(swap, true);
        return ROOT_GOING;
    }
    if (swap->step == ROOTSWAP_DRAINING) return drain(swap);
    return swap->step == ROOTSWAP_FOLDING ? fold(swap) : prepare(swap);
}

static int32_t work_beside(rootswap *swap) {
    int32_t code;
    rootswap_part_ways(swap);
    code = fold_or_drain(swap);
    rootswap_part_ways(swap);
    return code;
}

static int32_t open_step(rootswap *swap) {
    if (swap->step == ROOTSWAP_OPENING) return wait_for_ready(swap);
    if (swap->step == ROOTSWAP_RETURNING) return_with_keys(swap);
    else rootswap_answers(swap);
    return ROOT_GOING;
}

static int32_t ended_turn(rootswap *swap, int32_t code) {
    if (swap->step >= ROOTSWAP_RETURNING) rootswap_say_waited(swap);
    if (code == ROOT_EXIT_OK || swap->step != ROOTSWAP_OPENING) return code;
    return rootswap_is_outside(swap->running.memory) ? code : rootswap_back(swap, false);
}

static int32_t one_turn(rootswap *swap) {
    int32_t code = root_turn(&swap->running);
    if (code != ROOT_GOING) return ended_turn(swap, code);
    if (swap->step == ROOTSWAP_LOOKING) {
        look(swap);
        return ROOT_GOING;
    }
    return swap->step >= ROOTSWAP_OPENING ? open_step(swap) : work_beside(swap);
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
    const bool is_outside = rootswap_is_outside(memory);
    if (code == ROOT_GOING) return code;
    if (code == ROOT_EXIT_FAILED && !is_outside) return gives_up(swap);
    if (code != ROOT_EXIT_OK && !is_outside) return code;
    if (!port->stopped(port->context, &sight)) rootswap_say(swap, "the answer to the order cannot be written");
    return code == ROOT_EXIT_FAILED && !memory->poisoned ? ROOT_EXIT_AGAIN : code;
}

int32_t rootswap_turn(rootswap *swap) {
    return rootswap_ended_with(swap, one_turn(swap));
}
