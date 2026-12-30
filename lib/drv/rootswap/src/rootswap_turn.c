#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootswap/src/rootswap_internal.h"

static drvloop *loop_of(const rootswap *swap) {
    return &swap->running.memory->loop;
}

static void look(rootswap *swap) {
    const root_config *config = NULL;
    const rootswap_sight sight = rootswap_seen(swap);
    rootswap_found found = swap->port.look(swap->port.context, &sight, &config);
    drvloop_hurry(loop_of(swap), found != ROOTSWAP_NOTHING);
    if (found != ROOTSWAP_FOUND) return;
    if (!rootswap_prepare(swap, config)) {
        rootswap_refuse(swap, false);
        return;
    }
    swap->again_ms = sight.now_ms;
    swap->give_up_ms = sight.now_ms + ROOTSWAP_GIVE_UP_MS;
    swap->step = ROOTSWAP_FOLDING;
}

static int32_t drain(rootswap *swap) {
    uint64_t now = rootswap_now(swap);
    if (root_rests(swap->running.memory)) return rootswap_switch(swap);
    if (now < swap->until_ms) return ROOT_GOING;
    drvloop_shut(loop_of(swap), false);
    swap->again_ms = now + ROOTSWAP_AGAIN_MS;
    swap->step = ROOTSWAP_FOLDING;
    return ROOT_GOING;
}

static int32_t begin_drain(rootswap *swap) {
    uint64_t now = rootswap_now(swap);
    drvloop_shut(loop_of(swap), true);
    swap->shut_ms = now;
    swap->until_ms = now + ROOTSWAP_DRAIN_MS;
    swap->step = ROOTSWAP_DRAINING;
    return drain(swap);
}

static int32_t refuse(rootswap *swap, const char *sentence, bool with_reason) {
    rootswap_say(swap, sentence, with_reason);
    rootswap_refuse(swap, false);
    return ROOT_GOING;
}

static bool announce(rootswap *swap) {
    const rootswap_sight sight = rootswap_seen(swap);
    if (!swap->announced) swap->announced = swap->port.trying(swap->port.context, &sight);
    return swap->announced;
}

static int32_t fold(rootswap *swap) {
    uint64_t now = rootswap_now(swap);
    evhost_behind behind;
    if (evhost_beside_turn(&swap->beside, ROOTSWAP_FOLD_COST, &behind) != EVHOST_OK) {
        return refuse(swap, "the new application cannot read the event file: ", true);
    }
    if (now >= swap->give_up_ms) return refuse(swap, "no quiet moment for the new application", false);
    drvloop_hurry(loop_of(swap), behind.bytes > 0);
    if (behind.bytes > 0 || now < swap->again_ms || !root_calm(swap->running.memory)) return ROOT_GOING;
    if (!announce(swap)) return refuse(swap, "the answer to the order cannot be written", false);
    return begin_drain(swap);
}

static bool is_wanted_back(const rootswap *swap) {
    const rootswap_sight sight = rootswap_seen(swap);
    return swap->port.wants_back(swap->port.context, &sight);
}

static int32_t wait_for_ready(rootswap *swap) {
    if (swap->running.memory->ready_said || rootswap_now(swap) >= swap->until_ms) rootswap_open(swap);
    else if (is_wanted_back(swap)) return rootswap_back(swap, true);
    return ROOT_GOING;
}

static int32_t fold_or_drain(rootswap *swap) {
    if (is_wanted_back(swap)) {
        rootswap_refuse(swap, true);
        return ROOT_GOING;
    }
    return swap->step == ROOTSWAP_FOLDING ? fold(swap) : drain(swap);
}

int32_t rootswap_turn(rootswap *swap) {
    int32_t code = root_turn(&swap->running);
    if (code != ROOT_GOING) return code == ROOT_EXIT_OK || swap->step != ROOTSWAP_OPENING ? code : rootswap_back(swap, false);
    if (swap->step == ROOTSWAP_LOOKING) look(swap);
    if (swap->step == ROOTSWAP_LOOKING) return ROOT_GOING;
    return swap->step == ROOTSWAP_OPENING ? wait_for_ready(swap) : fold_or_drain(swap);
}
