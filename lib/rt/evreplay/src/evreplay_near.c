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
    if (replay->config.check_steps || replay->config.fold_only) return;
    replay->watched = evstep_near_init(&replay->near, &room, &replay->plan);
}

void evreplay_watch_step(evreplay *replay) {
    if (replay->watched) evstep_near_settle(&replay->near);
    replay->stepped = true;
}

bool evreplay_group_holds(evreplay *replay) {
    if (!replay->watched || !replay->stepped) return true;
    replay->stepped = false;
    evstep_near_release(&replay->near);
    if (evstep_near_holds(&replay->near)) return true;
    replay->rerun = true;
    replay->report.result = EVREPLAY_DIFFERENT;
    return false;
}
