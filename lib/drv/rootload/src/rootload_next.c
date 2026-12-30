#include <string.h>

#include "lib/base/core/hex.h"
#include "lib/drv/rootload/src/rootload_internal.h"

_Static_assert(sizeof(((evhost_code *)0)->digest) == ROOTORDER_DIGEST_BYTES, "a version names a digest");

static const char ALREADY[] = "this application runs already";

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

void rootload_refuse(rootload_next *next, const char *sentence) {
    static const char BEFORE[] = "the next application is refused: ";
    if (sentence[0] == '\0' || strcmp(sentence, next->said) == 0) return;
    rootload_tell_refusal(next->host->program, (core_str_t){BEFORE, sizeof BEFORE - 1u}, sentence);
    memcpy(next->said, sentence, strlen(sentence) + 1u);
}

static rootswap_found refused(rootload_next *next, const char *sentence) {
    next->work = ROOTLOAD_WAITS;
    rootload_refuse(next, sentence);
    rootload_answered(next, ROOTANSWER_REFUSED, sentence);
    return ROOTSWAP_NOTHING;
}

static void take_number(rootload_next *next, uint64_t number) {
    bool again = next->answer.number == number && next->answer.state != ROOTANSWER_REFUSED;
    if (!again) next->answer.tries = 0;
    if (!again) next->counted = false;
    next->answer.number = number;
    next->place.after = number;
    next->said[0] = '\0';
}

static bool is_kept(const rootload_next *next) {
    return rootload_is_way_back(next, &next->files[next->running]);
}

static bool count_try(rootload_next *next, const ports_kfs_t *data) {
    rootload_answered(next, ROOTANSWER_TRYING, "");
    return rootload_try_begin(next, data);
}

static rootswap_found begin_next(rootload_next *next) {
    uint8_t other = rootload_other(next);
    rootload *file = &next->files[other];
    rootload_place place = next->place;
    place.after = next->seen.order.number - 1u;
    if (!rootload_begin(file, &place)) return refused(next, file->sentence);
    next->work = ROOTLOAD_READS;
    return ROOTSWAP_GOING;
}

static rootswap_found leave_on(rootload_next *next) {
    rootload_left left = rootload_leave(next);
    if (left == ROOTLOAD_STUCK) return refused(next, "an application file before is still in use; start the program again");
    return left == ROOTLOAD_ALONE ? begin_next(next) : ROOTSWAP_GOING;
}

static rootswap_found load_next(rootload_next *next) {
    if (next->left == ROOTLOAD_STUCK) next->left = ROOTLOAD_LEAVING;
    next->work = ROOTLOAD_LEAVES;
    return leave_on(next);
}

static rootswap_found read_on(rootload_next *next) {
    uint8_t other = rootload_other(next);
    rootload *file = &next->files[other];
    rootapp_state state = rootload_turn(file);
    if (state == ROOTAPP_GOING) return ROOTSWAP_GOING;
    if (state == ROOTAPP_REFUSED) return refused(next, file->sentence);
    next->left = ROOTLOAD_LEAVING;
    if (memcmp(&file->order, &next->seen.order, sizeof file->order) != 0) return refused(next, "the order changed while it was read");
    next->work = ROOTLOAD_SEATS;
    if (rootload_seat(next, other) == ROOTAPP_REFUSED) return refused(next, next->seats[other].sentence);
    return ROOTSWAP_GOING;
}

static rootswap_found look_for_order(rootload_next *next, const rootswap_sight *sight) {
    const rootload *running = &next->files[next->running];
    if (!rootload_peek(&next->seen, &next->place)) {
        rootload_refuse(next, next->seen.sentence);
        return ROOTSWAP_NOTHING;
    }
    if (strcmp(next->seen.order.name, running->order.name) == 0) {
        take_number(next, next->seen.order.number);
        if (is_kept(next)) rootload_answered(next, ROOTANSWER_KEPT, ALREADY);
        else rootload_serving(next, next->running, ALREADY);
        return ROOTSWAP_NOTHING;
    }
    if (!is_kept(next) && sight->now_ms < next->keep_ms && !rootload_is_way_back(next, &next->seen)) return ROOTSWAP_NOTHING;
    take_number(next, next->seen.order.number);
    return count_try(next, sight->data) ? load_next(next) : refused(next, "its answer cannot be written into the data directory");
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

static void keep_running(rootload_next *next, uint64_t now_ms) {
    bool first = next->answer.running[0] == '\0';
    if (next->just_exchanged) next->keep_ms = now_ms + ROOTLOAD_KEEP_MS;
    next->just_exchanged = false;
    if (is_kept(next) || (!first && now_ms < next->keep_ms)) return;
    memcpy(next->answer.running, next->files[next->running].order.name, ROOTORDER_HEX_BYTES);
    next->answer.running[ROOTORDER_HEX_BYTES] = '\0';
    next->answer.served[0] = '\0';
    if (next->answer.state == ROOTANSWER_SERVING || first) next->answer.state = ROOTANSWER_KEPT;
    next->unwritten = true;
}

static rootswap_found leave_before(rootload_next *next, uint64_t now_ms) {
    next->look_ms = now_ms;
    if (rootload_leave(next) == ROOTLOAD_ALONE) next->said[0] = '\0';
    return ROOTSWAP_GOING;
}

static void note_skipped(rootload_next *next, uint64_t skipped) {
    if (next->answer.skipped != skipped) next->unwritten = true;
    next->answer.skipped = skipped;
}

static bool is_leaving(const rootload_next *next) {
    return next->left == ROOTLOAD_LEAVING || next->left == ROOTLOAD_SEARCHED;
}

static rootswap_found start_work(rootload_next *next, const rootswap_sight *sight) {
    if (sight->now_ms < next->look_ms) return ROOTSWAP_NOTHING;
    next->look_ms = sight->now_ms + ROOTLOAD_LOOK_MS;
    keep_running(next, sight->now_ms);
    note_skipped(next, sight->skipped);
    return is_leaving(next) ? leave_before(next, sight->now_ms) : look_for_order(next, sight);
}

static rootswap_found look(void *context, const rootswap_sight *sight, const root_config **config) {
    rootload_next *next = context;
    rootswap_found found;
    if (next->work == ROOTLOAD_LEAVES) found = leave_on(next);
    else if (next->work == ROOTLOAD_READS) found = read_on(next);
    else if (next->work == ROOTLOAD_SEATS) found = seat_on(next, config);
    else found = start_work(next, sight);
    if (next->unwritten && !rootload_answer_keep(next, sight->data)) rootload_refuse(next, "its answer cannot be written into the data directory");
    return found;
}

static bool instead(void *context, const root_config **config) {
    rootload_next *next = context;
    if (!rootload_instead(next)) return false;
    *config = &next->seats[next->running].config;
    rootload_tell_loaded(next->host->program, &next->files[next->running]);
    return true;
}

static bool keep_place(rootload_next *next, const ports_kfs_t *data, rootanswer_place place) {
    const rootanswer_place before = next->answer.begun;
    next->answer.begun = place;
    if (rootload_answer_keep(next, data)) return true;
    next->answer.begun = before;
    return false;
}

static bool starts(void *context, const rootswap_sight *sight) {
    rootload_next *next = context;
    if (!next->uncounted) return true;
    next->uncounted = false;
    return rootload_try_begin(next, sight->data);
}

static bool begins(void *context, const rootswap_sight *sight, const rawfile_place *place) {
    rootload_next *next = context;
    rootanswer_place begun = {.offset = place->offset, .group = place->group, .crc = place->crc};
    memcpy(begun.digest, next->files[rootload_other(next)].order.name, ROOTANSWER_HEX_BYTES);
    return keep_place(next, sight->data, begun);
}

static bool begun(void *context, evhost_left *left) {
    const rootload_next *next = context;
    const rootanswer_place *place = &next->answer.begun;
    if (!rootanswer_has_begun(place)) return false;
    left->place = (rawfile_place){.offset = place->offset, .group = place->group, .crc = place->crc};
    return core_hex_read(left->digest, core_str_from_cstr(place->digest), sizeof left->digest);
}

static void answer_switched(rootload_next *next, const char *sentence) {
    const uint8_t other = rootload_other(next);
    if (rootload_is_way_back(next, &next->files[other])) rootload_answered(next, ROOTANSWER_KEPT, sentence);
    else rootload_serving(next, other, sentence);
}

static void answer_end(rootload_next *next, const rootswap_ended *how) {
    if (how->end == ROOTSWAP_SWITCHED) answer_switched(next, how->sentence);
    else rootload_answered(next, how->wanted ? ROOTANSWER_KEPT : ROOTANSWER_REFUSED, how->sentence);
}

static bool settled(void *context, const rootswap_sight *sight, const rootswap_ended *how) {
    if (how != NULL) answer_end(context, how);
    return keep_place(context, sight->data, (rootanswer_place){.offset = 0});
}

static bool stopped(void *context, const rootswap_sight *sight) {
    return rootload_try_back(context, sight->data);
}

static bool wants_back(void *context, const rootswap_sight *sight) {
    rootload_next *next = context;
    if (sight->now_ms < next->look_ms) return false;
    next->look_ms = sight->now_ms + ROOTLOAD_LOOK_MS;
    if (!rootload_peek(&next->seen, &next->place) || !rootload_is_way_back(next, &next->seen)) return false;
    if (strcmp(next->seen.order.name, next->files[next->running].order.name) != 0) return false;
    take_number(next, next->seen.order.number);
    return true;
}

static void ended(void *context, const rootswap_ended *how) {
    rootload_next *next = context;
    next->left = ROOTLOAD_LEAVING;
    if (how->end == ROOTSWAP_REFUSED) answer_end(next, how);
    if (how->end != ROOTSWAP_SWITCHED) return;
    next->running = rootload_other(next);
    next->just_exchanged = true;
    rootload_tell_loaded(next->host->program, &next->files[next->running]);
}

rootswap_port rootload_next_port(rootload_next *next) {
    return (rootswap_port){.context = next, .look = look, .instead = instead, .starts = starts, .begins = begins, .begun = begun,
                           .settled = settled, .stopped = stopped, .wants_back = wants_back, .ended = ended};
}
