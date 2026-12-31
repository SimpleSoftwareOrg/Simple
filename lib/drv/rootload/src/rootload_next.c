#include <string.h>

#include "lib/base/core/hex.h"
#include "lib/drv/rootload/src/rootload_internal.h"

_Static_assert(sizeof(((evhost_code *)0)->digest) == ROOTORDER_DIGEST_BYTES, "a version names a digest");

static const char UNWRITTEN[] = "its answer cannot be written into the data directory";
static const char STILL_IN_USE[] = "an application file before is still in use; start the program again";

uint8_t rootload_other(const rootload_next *next) {
    return next->running == 0 ? 1u : 0u;
}

static void name_versions(rootload_next *next, uint8_t which) {
    evhost_config *hosting = &next->seats[which].seat.hosting;
    hosting->codes = next->codes[which];
    hosting->code_count = hosting->application->system_count;
    for (uint16_t system = 0; system < hosting->code_count; system++) {
        next->codes[which][system] = (evhost_code){.form = EV_VERSION_SHARED_OBJECT};
        memcpy(next->codes[which][system].digest, next->files[which].order.digest, ROOTORDER_DIGEST_BYTES);
    }
}

rootapp_state rootload_seat_turn(rootload_next *next, uint8_t which) {
    rootapp_state state = rootapp_turn(&next->seats[which]);
    if (state == ROOTAPP_READY) name_versions(next, which);
    return state;
}

static rootload_pages page_room(const rootload_next *next, uint8_t which) {
    const rootload_pages none = {.start = NULL};
    const rootload_pages room = next->host->page_rooms == NULL ? none : next->host->page_rooms[which];
    if (next->used[which] && room.bytes > 0) memset(room.start, 0, room.bytes);
    return room;
}

rootapp_state rootload_seat(rootload_next *next, uint8_t which) {
    evseat_room room = next->host->rooms[which];
    const rootload_pages page = page_room(next, which);
    const rootapp_host given = {.room = &room, .page_room = page.start, .page_room_bytes = page.bytes, .local_allowed = next->host->local_allowed};
    room.states_are_zero = room.states_are_zero && !next->used[which];
    next->used[which] = true;
    return rootapp_begin(&next->seats[which], next->files[which].exported, &given);
}

static void tell_once(rootload_next *next, const char *before, const char *sentence) {
    if (sentence[0] == '\0' || strcmp(sentence, next->said) == 0) return;
    rootload_tell_refusal(next->host->program, core_str_from_cstr(before), sentence);
    memcpy(next->said, sentence, strlen(sentence) + 1u);
}

void rootload_refuse(rootload_next *next, const char *sentence) {
    tell_once(next, "the next application is refused: ", sentence);
}

static rootswap_found refused(rootload_next *next, const char *sentence) {
    next->work = ROOTLOAD_WAITS;
    rootload_refuse(next, sentence);
    rootplan_refuses(&next->plan, sentence);
    return ROOTSWAP_NOTHING;
}

static rootswap_found left_to_a_start(rootload_next *next, const ports_kfs_t *data, const char *sentence) {
    const rootplan_ended end = {.end = ROOTPLAN_AT_START, .digest = next->seen.order.name, .sentence = sentence};
    next->work = ROOTLOAD_WAITS;
    next->said[0] = '\0';
    rootload_tell_refusal(next->host->program, core_str_from_cstr("the next application waits for a start: "), sentence);
    if (!rootplan_settles(&next->plan, data, &end)) rootplan_ends(&next->plan, &end);
    return ROOTSWAP_NOTHING;
}

static rootswap_found retry_unblamed(rootload_next *next, const rootswap_sight *sight, const char *sentence, bool has_mark) {
    bool began = false;
    if (rootswap_retry_fail(&next->retry, sight->now_ms, &began)) return left_to_a_start(next, sight->data, sentence);
    next->work = ROOTLOAD_WAITS;
    if (has_mark) {
        const rootplan_ended unblamed = {.end = ROOTPLAN_UNBLAMED, .digest = next->seen.order.name, .sentence = sentence};
        if (!rootplan_settles(&next->plan, sight->data, &unblamed)) rootanswer_say(&next->plan.answer, sentence);
    } else {
        rootanswer_say(&next->plan.answer, sentence);
    }
    next->plan.after = next->seen.order.number - 1u;
    next->plan.tries_it = false;
    if (began) tell_once(next, "the next application waits to be tried again: ", sentence);
    return ROOTSWAP_NOTHING;
}

static rootswap_found begin_next(rootload_next *next, const rootswap_sight *sight) {
    uint8_t other = rootload_other(next);
    rootload *file = &next->files[other];
    rootload_place place = next->place;
    place.after = next->seen.order.number - 1u;
    if (!rootload_begin(file, &place)) {
        return file->may_pass ? retry_unblamed(next, sight, file->sentence, true) : refused(next, file->sentence);
    }
    next->work = ROOTLOAD_READS;
    return ROOTSWAP_GOING;
}

static rootswap_found leave_on(rootload_next *next, const rootswap_sight *sight) {
    rootload_left left = rootload_leave(next);
    if (left == ROOTLOAD_STUCK) {
        const bool full = next->search.where == 0 && next->search.maps_full;
        return left_to_a_start(next, sight->data, full ? rootload_maps_full : STILL_IN_USE);
    }
    return left == ROOTLOAD_ALONE ? begin_next(next, sight) : ROOTSWAP_GOING;
}

static rootswap_found load_next(rootload_next *next, const rootswap_sight *sight) {
    if (next->search.where == 0 && next->search.maps_full) return left_to_a_start(next, sight->data, rootload_maps_full);
    if (next->left == ROOTLOAD_STUCK) next->left = ROOTLOAD_LEAVING;
    next->work = ROOTLOAD_LEAVES;
    return leave_on(next, sight);
}

static void note_recovered(rootload_next *next) {
    if (!rootswap_retry_ok(&next->retry)) return;
    next->said[0] = '\0';
    rootload_tell_refusal(next->host->program, core_str_from_cstr("the next application: "), "the error that held the exchange is over");
}

static rootswap_found read_on(rootload_next *next, const rootswap_sight *sight) {
    uint8_t other = rootload_other(next);
    rootload *file = &next->files[other];
    rootapp_state state = rootload_turn(file);
    if (state == ROOTAPP_GOING) return ROOTSWAP_GOING;
    if (state == ROOTAPP_REFUSED) {
        return file->may_pass ? retry_unblamed(next, sight, file->sentence, true) : refused(next, file->sentence);
    }
    next->left = ROOTLOAD_LEAVING;
    if (memcmp(&file->order, &next->seen.order, sizeof file->order) != 0) return refused(next, "the order changed while it was read");
    next->work = ROOTLOAD_SEATS;
    if (rootload_seat(next, other) == ROOTAPP_REFUSED) return refused(next, next->seats[other].sentence);
    return ROOTSWAP_GOING;
}

static rootswap_found count_seen_order(rootload_next *next, const rootswap_sight *sight, rootplan_sight found) {
    if (rootplan_counts(&next->plan, sight->data)) {
        if (found == ROOTPLAN_HAS_IT) note_recovered(next);
        next->said[0] = '\0';
        return found == ROOTPLAN_TRIES_IT ? load_next(next, sight) : ROOTSWAP_NOTHING;
    }
    if (found == ROOTPLAN_TRIES_IT) return retry_unblamed(next, sight, UNWRITTEN, false);
    rootload_refuse(next, UNWRITTEN);
    return ROOTSWAP_NOTHING;
}

static rootswap_found look_for_order(rootload_next *next, const rootswap_sight *sight) {
    rootplan_order order;
    rootplan_sight found;
    next->place.after = next->plan.after;
    if (!rootload_peek(&next->seen, &next->place)) {
        rootload_refuse(next, next->seen.sentence);
        return ROOTSWAP_NOTHING;
    }
    order = (rootplan_order){.number = next->seen.order.number, .digest = next->seen.order.name};
    if (rootswap_retry_waits(&next->retry, order.number, sight->now_ms)) return ROOTSWAP_NOTHING;
    found = rootplan_sees(&next->plan, &order, sight->now_ms);
    if (found == ROOTPLAN_LEAVES) return ROOTSWAP_NOTHING;
    rootswap_retry_begin(&next->retry, order.number, sight->now_ms);
    return count_seen_order(next, sight, found);
}

static rootswap_found seat_on(rootload_next *next, const root_config **config) {
    uint8_t other = rootload_other(next);
    rootapp_state state = rootload_seat_turn(next, other);
    if (state == ROOTAPP_GOING) return ROOTSWAP_GOING;
    if (state == ROOTAPP_REFUSED) return refused(next, next->seats[other].sentence);
    next->work = ROOTLOAD_WAITS;
    *config = &next->seats[other].config;
    return ROOTSWAP_FOUND;
}

static rootswap_found leave_before(rootload_next *next, uint64_t now_ms) {
    next->look_ms = now_ms;
    if (rootload_leave(next) == ROOTLOAD_ALONE) {
        next->said[0] = '\0';
        if (next->search.maps_full) tell_once(next, "the next application waits for a start: ", rootload_maps_full);
    }
    return ROOTSWAP_GOING;
}

static void note_skipped(rootload_next *next, uint64_t skipped) {
    if (next->plan.answer.skipped != skipped) next->plan.unwritten = true;
    next->plan.answer.skipped = skipped;
}

static bool is_leaving(const rootload_next *next) {
    return next->left == ROOTLOAD_LEAVING || next->left == ROOTLOAD_SEARCHED;
}

static rootswap_found start_work(rootload_next *next, const rootswap_sight *sight) {
    if (sight->now_ms < next->look_ms) return ROOTSWAP_NOTHING;
    next->look_ms = sight->now_ms + ROOTLOAD_LOOK_MS;
    rootplan_serves(&next->plan, sight->now_ms);
    note_skipped(next, sight->skipped);
    return is_leaving(next) ? leave_before(next, sight->now_ms) : look_for_order(next, sight);
}

static rootswap_found look(void *context, const rootswap_sight *sight, const root_config **config) {
    rootload_next *next = context;
    rootswap_found found;
    if (next->work == ROOTLOAD_LEAVES) found = leave_on(next, sight);
    else if (next->work == ROOTLOAD_READS) found = read_on(next, sight);
    else if (next->work == ROOTLOAD_SEATS) found = seat_on(next, config);
    else found = start_work(next, sight);
    if (next->plan.unwritten && !rootplan_keep(&next->plan, sight->data) && !next->retry.failing && !next->retry.waiting) {
        rootload_refuse(next, UNWRITTEN);
    }
    return found;
}

static bool instead(void *context, const root_config **config) {
    rootload_next *next = context;
    if (!rootload_instead(next)) return false;
    *config = &next->seats[next->running].config;
    rootload_tell_loaded(next->host->program, &next->files[next->running]);
    return true;
}

static bool starts(void *context, const rootswap_sight *sight) {
    rootload_next *next = context;
    return rootplan_counts(&next->plan, sight->data);
}

static bool begins(void *context, const rootswap_sight *sight, const rawfile_place *place) {
    rootload_next *next = context;
    rootanswer_place begun = {.offset = place->offset, .group = place->group, .crc = place->crc};
    if (!next->plan.tries_it && next->plan.book == ROOTPLAN_UNCOUNTED) {
        next->plan.tries_it = true;
        next->plan.owes_mark = true;
        if (!rootplan_counts(&next->plan, sight->data)) return false;
    }
    memcpy(begun.digest, next->files[rootload_other(next)].order.name, ROOTANSWER_HEX_BYTES);
    return rootplan_begins(&next->plan, sight->data, &begun);
}

static bool begun(void *context, evhost_left *left) {
    const rootload_next *next = context;
    const rootanswer_place *place = &next->plan.answer.begun;
    if (!rootanswer_has_begun(place)) return false;
    left->place = (rawfile_place){.offset = place->offset, .group = place->group, .crc = place->crc};
    return core_hex_read(left->digest, core_str_from_cstr(place->digest), sizeof left->digest);
}

static rootplan_ended ended_as(const rootload_next *next, const rootswap_ended *how) {
    rootplan_ended ended = {.end = ROOTPLAN_REFUSED, .digest = next->files[rootload_other(next)].order.name, .sentence = how->sentence};
    if (how->unblamed) ended.end = ROOTPLAN_UNBLAMED;
    else if (how->end == ROOTSWAP_SWITCHED) ended.end = ROOTPLAN_SWITCHED;
    else if (how->end == ROOTSWAP_AT_START) ended.end = ROOTPLAN_AT_START;
    else if (how->wanted) ended.end = ROOTPLAN_CAME_BACK;
    return ended;
}

static bool settled(void *context, const rootswap_sight *sight, const rootswap_ended *how) {
    rootload_next *next = context;
    rootplan_ended end;
    if (how == NULL) return rootplan_settles(&next->plan, sight->data, NULL);
    end = ended_as(next, how);
    return rootplan_settles(&next->plan, sight->data, &end);
}

static bool stopped(void *context, const rootswap_sight *sight) {
    rootload_next *next = context;
    next->is_stopped = true;
    return rootplan_stops(&next->plan, sight->data);
}

static bool gives_up(void *context, const rootswap_sight *sight) {
    rootload_next *next = context;
    return rootplan_gives_up(&next->plan, sight->data);
}

static bool wants_back(void *context, const rootswap_sight *sight) {
    rootload_next *next = context;
    rootplan_order order;
    if (sight->now_ms < next->look_ms) return false;
    next->look_ms = sight->now_ms + ROOTLOAD_LOOK_MS;
    next->place.after = next->plan.after;
    if (!rootload_peek(&next->seen, &next->place)) return false;
    order = (rootplan_order){.number = next->seen.order.number, .digest = next->seen.order.name};
    return rootplan_wants_back(&next->plan, &order);
}

static void ended(void *context, const rootswap_ended *how) {
    rootload_next *next = context;
    next->left = ROOTLOAD_LEAVING;
    if (!how->unblamed && (how->end == ROOTSWAP_REFUSED || how->end == ROOTSWAP_AT_START)) {
        const rootplan_ended end = ended_as(next, how);
        rootplan_ends(&next->plan, &end);
    }
    if (how->end != ROOTSWAP_SWITCHED) return;
    next->running = rootload_other(next);
    rootload_tell_loaded(next->host->program, &next->files[next->running]);
}

rootswap_port rootload_next_port(rootload_next *next) {
    return (rootswap_port){.context = next, .retry = &next->retry, .look = look, .instead = instead, .starts = starts, .begins = begins, .begun = begun,
                           .settled = settled, .stopped = stopped, .gives_up = gives_up, .wants_back = wants_back, .ended = ended};
}
