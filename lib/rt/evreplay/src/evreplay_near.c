#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evreplay/src/evreplay_internal.h"

evstep_near *evreplay_near(evreplay *replay) {
    return replay->watched ? &replay->near : NULL;
}

void evreplay_watch(evreplay *replay) {
    evstep_near_room room = {replay->watches, EVREPLAY_WATCHES, replay->pages, EVREPLAY_PAGES};
    replay->watched = false;
    replay->summed_at = 0;
    replay->unsummed_groups = 0;
    if (replay->config.check_steps || replay->config.fold_only) return;
    replay->watched = evstep_near_init(&replay->near, &room, &replay->plan);
}

void evreplay_watch_step(evreplay *replay) {
    if (replay->watched) evstep_near_settle(&replay->near);
    replay->stepped = true;
}

bool evreplay_sums_hold(evreplay *replay) {
    if (!replay->watched || (!replay->stepped && replay->unsummed_groups == 0)) return true;
    replay->stepped = false;
    replay->unsummed_groups = 0;
    if (evstep_near_holds(&replay->near)) return true;
    replay->rerun = true;
    replay->report.result = EVREPLAY_DIFFERENT;
    return false;
}

static bool sum_due(const evreplay *replay, uint64_t offset) {
    if (replay->unsummed_groups == 0) return false;
    return replay->unsummed_groups >= EVREPLAY_SUM_GROUPS || offset - replay->summed_at >= EVREPLAY_SUM_BYTES;
}

bool evreplay_group_ends(evreplay *replay, uint64_t offset) {
    if (replay->stepped) replay->unsummed_groups++;
    replay->stepped = false;
    if (!sum_due(replay, offset)) return true;
    replay->summed_at = offset;
    return evreplay_sums_hold(replay);
}
