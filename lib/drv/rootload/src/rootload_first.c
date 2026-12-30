#include <stddef.h>

#include "lib/drv/rootload/src/rootload_internal.h"

static bool seat_all(rootload_next *next) {
    rootapp_state state = rootload_seat(next, next->running);
    while (state == ROOTAPP_GOING) state = rootload_seat_turn(next, next->running);
    return state == ROOTAPP_READY;
}

static const char *run_before(rootload_next *next) {
    rootload *file = &next->files[0];
    rootload_place place = next->place;
    place.digest = next->answer.running;
    if (!rootload_ordered(file, &place)) return file->sentence;
    if (seat_all(next)) return NULL;
    next->left = ROOTLOAD_LEAVING;
    next->running = 1;
    return next->seats[0].sentence;
}

static bool one_that_ran_before(rootload_next *next) {
    static const char BEFORE[] = "the application that ran before is refused: ";
    const char *sentence;
    if (next->answer.running[0] == '\0') return false;
    sentence = run_before(next);
    if (sentence == NULL) return true;
    rootload_tell_refusal(next->host->program, (core_str_t){BEFORE, sizeof BEFORE - 1u}, sentence);
    next->answer.running[0] = '\0';
    return false;
}

const char *rootload_first(rootload_next *next) {
    rootload_place place = next->place;
    rootload *file;
    if (one_that_ran_before(next)) return NULL;
    file = &next->files[next->running];
    place.after = 0;
    if (!rootload_ordered(file, &place)) return file->sentence;
    if (!seat_all(next)) return next->seats[next->running].sentence;
    next->place.after = file->order.number;
    next->answer.number = file->order.number;
    return NULL;
}
