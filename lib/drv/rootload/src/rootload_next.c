#include <string.h>

#include "lib/drv/rootload/src/rootload_internal.h"

enum { LOOK_EVERY_MS = 1000 };

static const char STILL_LOADED[] = "another application file is still loaded; start the program again";

static uint8_t other_of(const rootload_next *next) {
    return next->running == 0 ? 1u : 0u;
}

rootapp_state rootload_seat(rootload_next *next, uint8_t which) {
    evseat_room room = next->host->rooms[which];
    const rootapp_host given = {.room = &room, .local_allowed = next->host->local_allowed};
    room.states_are_zero = room.states_are_zero && !next->used[which];
    next->used[which] = true;
    return rootapp_begin(&next->seats[which], next->files[which].exported, &given);
}

static void refuse(rootload_next *next, const char *sentence) {
    static const char BEFORE[] = "the next application is refused: ";
    if (sentence[0] == '\0' || strcmp(sentence, next->said) == 0) return;
    rootload_tell_refusal(next->host->program, (core_str_t){BEFORE, sizeof BEFORE - 1u}, sentence);
    memcpy(next->said, sentence, strlen(sentence) + 1u);
}

static rootswap_found refuse_all(rootload_next *next) {
    static rootload unread;
    rootload_place place = next->place;
    place.after = UINT64_MAX;
    if (!rootload_ordered(&unread, &place) && unread.order.number > next->place.after) refuse(next, STILL_LOADED);
    return ROOTSWAP_NOTHING;
}

static rootswap_found look_for_order(rootload_next *next) {
    rootload *file = &next->files[other_of(next)];
    bool taken;
    if (next->held) return refuse_all(next);
    taken = rootload_ordered(file, &next->place);
    if (file->order.number > next->place.after) {
        next->place.after = file->order.number;
        next->said[0] = '\0';
    }
    if (!taken) {
        refuse(next, file->sentence);
        return ROOTSWAP_NOTHING;
    }
    next->held = true;
    next->seating = true;
    if (rootload_seat(next, other_of(next)) != ROOTAPP_REFUSED) return ROOTSWAP_GOING;
    next->seating = false;
    refuse(next, next->seats[other_of(next)].sentence);
    return ROOTSWAP_NOTHING;
}

static rootswap_found seat_on(rootload_next *next, const root_config **config) {
    rootapp *seat = &next->seats[other_of(next)];
    rootapp_state state = rootapp_turn(seat);
    if (state == ROOTAPP_GOING) return ROOTSWAP_GOING;
    next->seating = false;
    if (state == ROOTAPP_READY) {
        *config = &seat->config;
        return ROOTSWAP_FOUND;
    }
    refuse(next, seat->sentence);
    return ROOTSWAP_NOTHING;
}

static rootswap_found look(void *context, uint64_t now_ms, const root_config **config) {
    rootload_next *next = context;
    if (next->seating) return seat_on(next, config);
    if (now_ms < next->look_ms) return ROOTSWAP_NOTHING;
    next->look_ms = now_ms + LOOK_EVERY_MS;
    return look_for_order(next);
}

static void ended(void *context, rootswap_end end) {
    rootload_next *next = context;
    if (end == ROOTSWAP_SWITCHED) {
        next->running = other_of(next);
        rootload_tell_loaded(next->host->program, &next->files[next->running]);
    }
}

rootswap_port rootload_next_port(rootload_next *next) {
    return (rootswap_port){.context = next, .look = look, .ended = ended};
}
