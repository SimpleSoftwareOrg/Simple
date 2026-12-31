#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootserve/rootserve.h"
#include "lib/drv/rootswap/src/rootswap_internal.h"

static drvloop *loop_of(const rootswap *swap) {
    return &swap->running.memory->loop;
}

static rootswap_found look_apart(rootswap *swap, const rootswap_sight *sight, const root_config **config) {
    const rootswap_port *port = &swap->port;
    const bool was_beside = swap->is_beside;
    const rootswap_found found = port->look(port->context, sight, config);
    swap->is_beside = found != ROOTSWAP_NOTHING;
    if (was_beside || swap->is_beside) swap->owes_wipe = true;
    return found;
}

static void look(rootswap *swap) {
    const root_config *config = NULL;
    const rootswap_sight sight = rootswap_seen(swap);
    rootswap_retry *retry = rootswap_retry_of(swap);
    rootswap_found found;
    if (swap->port.retry == NULL && rootswap_retry_waits(retry, retry->order, sight.now_ms)) return;
    found = look_apart(swap, &sight, &config);
    drvloop_hurry(loop_of(swap), found != ROOTSWAP_NOTHING);
    if (found != ROOTSWAP_FOUND) return;
    if (retry->give_up_ms == 0) retry->give_up_ms = sight.now_ms + ROOTSWAP_GIVE_UP_MS;
    swap->other.config = config;
    swap->ordered_ms = sight.now_ms;
    swap->again_ms = sight.now_ms;
    swap->again_wait_ms = ROOTSWAP_AGAIN_MS;
    rootswap_signin_reset(&swap->signin);
    swap->step = ROOTSWAP_SEATING;
    swap->beside_next = true;
}

static bool retry_timed_out(const rootswap_retry *retry, uint64_t now) {
    return retry->failing && now >= retry->give_up_ms;
}

static int32_t prepare_seat(rootswap *swap) {
    if (rootswap_seat(swap, swap->other.config)) {
        swap->step = ROOTSWAP_BEGINNING;
        return ROOT_GOING;
    }
    if (!rootswap_is_outside(swap->other.memory)) rootswap_refuse(swap, false);
    else rootswap_disk_wait(swap, NULL, EVHOST_OK);
    return ROOT_GOING;
}

static int32_t prepare_fold(rootswap *swap) {
    const evhost_rc result = rootswap_folds(swap);
    if (result == EVHOST_OK) {
        swap->step = ROOTSWAP_FOLDING;
        return ROOT_GOING;
    }
    if (result == EVHOST_POISONED) return rootswap_poisoned(swap);
    if (rootswap_is_disk_rc(result)) {
        rootswap_disk_wait(swap, "the new application cannot read the event file for now: ", result);
        return ROOT_GOING;
    }
    rootswap_refuse(swap, false);
    return ROOT_GOING;
}

static int32_t prepare(rootswap *swap) {
    return swap->step == ROOTSWAP_SEATING ? prepare_seat(swap) : prepare_fold(swap);
}

static uint64_t longer_pause(uint64_t pause_ms) {
    const uint64_t left = ROOTSWAP_AGAIN_MOST_MS - pause_ms;
    return left < pause_ms ? ROOTSWAP_AGAIN_MOST_MS : pause_ms + pause_ms;
}

static int32_t end_drain(rootswap *swap, uint64_t now) {
    rootswap_shut(swap, false);
    rootswap_retry_recovered(swap);
    swap->again_ms = now + swap->again_wait_ms;
    swap->again_wait_ms = longer_pause(swap->again_wait_ms);
    swap->step = ROOTSWAP_FOLDING;
    swap->beside_next = false;
    return ROOT_GOING;
}

static int32_t drain(rootswap *swap) {
    uint64_t now = rootswap_now(swap);
    if (root_rests(swap->running.memory) && evhost_seal(&swap->running.memory->host)) return rootswap_switch(swap);
    if (now < swap->until_ms) return ROOT_GOING;
    return end_drain(swap, now);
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
static const char NO_QUIET[] = "no quiet moment for the new application";

static bool answers_are_whole(const rootswap *swap) {
    const root_crew crew = root_crew_of(&swap->other);
    return root_kept_whole(&crew, &swap->beside.folding.plan, &swap->running.memory->stores);
}

static int32_t begin_when_all_is_there(rootswap *swap) {
    if (!rootswap_signin_answers(swap)) return ROOT_GOING;
    if (answers_are_whole(swap)) return begin_drain(swap);
    rootswap_leave_to_a_start(swap, NOT_WHOLE);
    return ROOT_GOING;
}

static bool is_quiet(const rootswap *swap, uint64_t now) {
    return now - swap->ordered_ms >= ROOTSWAP_REQUESTS_MS || root_calm(swap->running.memory);
}

static bool keeps_folding(const rootswap *swap, const evhost_behind *behind, uint64_t now) {
    return behind->bytes > 0 || now < swap->again_ms || !is_quiet(swap, now);
}

static int32_t fold(rootswap *swap, uint64_t now) {
    const rootswap_retry *retry = rootswap_retry_of(swap);
    evhost_behind behind;
    evhost_rc result = evhost_beside_turn(&swap->beside, ROOTSWAP_FOLD_COST, &behind);
    if (result != EVHOST_OK) return rootswap_fold_failed(swap, result);
    if (now >= retry->give_up_ms) return rootswap_refuse_for(swap, NO_QUIET, EVHOST_OK);
    drvloop_hurry(loop_of(swap), behind.bytes > 0);
    if (behind.bytes == 0 && reads_back_long(swap)) {
        rootswap_leave_to_a_start(swap, LONG_LOOK);
        return ROOT_GOING;
    }
    if (keeps_folding(swap, &behind, now)) return ROOT_GOING;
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
    const uint64_t now = rootswap_now(swap);
    const rootswap_retry *retry = rootswap_retry_of(swap);
    if (is_wanted_back(swap)) {
        rootswap_refuse(swap, true);
        return ROOT_GOING;
    }
    if (swap->step == ROOTSWAP_DRAINING) return drain(swap);
    if (now < retry->next_ms) return ROOT_GOING;
    if (retry_timed_out(retry, now)) {
        rootswap_disk_wait(swap, NULL, EVHOST_OK);
        return ROOT_GOING;
    }
    return swap->step == ROOTSWAP_FOLDING ? fold(swap, now) : prepare(swap);
}

static int32_t work_beside(rootswap *swap) {
    const rootswap_step before = swap->step;
    int32_t code = fold_or_drain(swap);
    swap->owes_wipe = true;
    swap->beside_next = before < swap->step && swap->step <= ROOTSWAP_FOLDING;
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

static int32_t serve_or_swap(rootswap *swap) {
    const int32_t code = root_turn(&swap->running);
    if (code != ROOT_GOING) return ended_turn(swap, code);
    if (swap->step == ROOTSWAP_LOOKING && !swap->is_beside) {
        look(swap);
        return ROOT_GOING;
    }
    if (swap->step >= ROOTSWAP_OPENING) return open_step(swap);
    if (swap->step == ROOTSWAP_DRAINING && !root_rests(swap->running.memory) && rootswap_now(swap) >= swap->until_ms) {
        return end_drain(swap, rootswap_now(swap));
    }
    swap->beside_next = true;
    swap->owes_wipe = true;
    return ROOT_GOING;
}

static int32_t one_turn(rootswap *swap) {
    if (swap->step == ROOTSWAP_STARTING) return rootswap_start_new(swap);
    if (swap->step == ROOTSWAP_RESTORING) return rootswap_finish_back(swap);
    if (swap->beside_next && swap->step == ROOTSWAP_LOOKING) {
        swap->beside_next = false;
        look(swap);
        return ROOT_GOING;
    }
    if (swap->beside_next && swap->step < ROOTSWAP_OPENING) return work_beside(swap);
    return serve_or_swap(swap);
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
