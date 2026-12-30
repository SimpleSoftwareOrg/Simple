#include <stddef.h>

#include "lib/drv/rootload/src/rootload_internal.h"

static bool seat_all(rootload_next *next, uint8_t which) {
    rootapp_state state = rootload_seat(next, which);
    while (state == ROOTAPP_GOING) state = rootload_seat_turn(next, which);
    return state == ROOTAPP_READY;
}

static void take_the_other_room(rootload_next *next) {
    if (next->left != ROOTLOAD_ALONE && !rootload_leave_now(next)) return;
    next->left = ROOTLOAD_LEAVING;
    next->running = rootload_other(next);
}

static const char *run_named(rootload_next *next, const char *digest) {
    const uint8_t which = next->running;
    rootload *file = &next->files[which];
    rootload_place place = next->place;
    place.digest = digest;
    if (!rootload_ordered(file, &place)) return file->sentence;
    if (seat_all(next, which)) return NULL;
    take_the_other_room(next);
    return next->seats[which].sentence;
}

static bool one_that_ran(rootload_next *next, char *digest, const char *before) {
    const char *sentence;
    if (digest[0] == '\0') return false;
    sentence = run_named(next, digest);
    if (sentence == NULL) return true;
    rootload_tell_refusal(next->host->program, core_str_from_cstr(before), sentence);
    digest[0] = '\0';
    return false;
}

static bool one_that_served(rootload_next *next) {
    if (!one_that_ran(next, next->answer.served, "the application that served last is refused: ")) return false;
    next->just_exchanged = true;
    next->uncounted = true;
    return true;
}

const char *rootload_first(rootload_next *next) {
    rootload_place place = next->place;
    rootload *file;
    if (one_that_served(next) || one_that_ran(next, next->answer.running, "the application that ran before is refused: ")) return NULL;
    file = &next->files[next->running];
    place.after = 0;
    if (!rootload_ordered(file, &place)) return file->sentence;
    if (!seat_all(next, next->running)) return next->seats[next->running].sentence;
    next->place.after = file->order.number;
    next->answer.number = file->order.number;
    return NULL;
}

static const char *seat_ordered(rootload_next *next, uint8_t which) {
    rootload *file = &next->files[which];
    rootload_place place = next->place;
    place.after = 0;
    if (!rootload_ordered(file, &place)) return file->sentence;
    next->left = ROOTLOAD_LEAVING;
    if (rootload_is_way_back(next, file)) return "the order names the application that cannot read the event file";
    return seat_all(next, which) ? NULL : next->seats[which].sentence;
}

bool rootload_instead(rootload_next *next) {
    uint8_t other = rootload_other(next);
    const rootload *file = &next->files[other];
    const char *sentence;
    if (!rootload_is_way_back(next, &next->files[next->running]) || !rootload_leave_now(next)) return false;
    sentence = seat_ordered(next, other);
    if (sentence != NULL) {
        rootload_refuse(next, sentence);
        return false;
    }
    next->running = other;
    next->place.after = file->order.number;
    next->answer.number = file->order.number;
    next->just_exchanged = true;
    rootload_serving(next, other, "the application before cannot read the event file any more");
    return true;
}
