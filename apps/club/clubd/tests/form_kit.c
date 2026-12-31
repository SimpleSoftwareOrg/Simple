#include "apps/club/clubd/tests/form_kit.h"

#include <stdio.h>
#include <string.h>

#include "apps/club/host/club_rooms.h"

enum { FORM_TARGET_BYTES = 128, FORM_FOUND = 200 };

static const char *const form_addresses[FORM_KIT_LOOKS] = {"/", "/nights", "/shifts", "/posts", "/money", "/bar", "/menu", "/knowhow",
                                                           "/cases", "/inbox", "/guests", "/people", "/screens", "/night/2027-01-15",
                                                           "/night/2027-01-16", "/night/2027-01-16/money", "/night/2027-01-16/sold", "/no-such-page"};

static const struct {
    const char *tool;
    const char *words;
} form_calls[FORM_KIT_CALLS] = {{"knowhow", "\"action\":\"create\",\"title\":\"Closing the bar\",\"body\":\"Wipe the counter.\""},
                               {"knowhow", "\"action\":\"list\""},
                               {"cases", "\"action\":\"list\""},
                               {"posting", "\"action\":\"waiting\""},
                               {"posting", "\"action\":\"alerts\""},
                               {"people", "\"action\":\"list\""}};

static bool form_look(form_kit_run *run, size_t place) {
    static char target[FORM_TARGET_BYTES];
    (void)snprintf(target, sizeof target, "/look?at=%s&wide=412&line=38", form_addresses[place]);
    run->status[place] = page_kit_get(target, "page01");
    run->look_bytes[place] = strlen(page_kit_reply);
    return run->status[place] != 0 && sha256_of(page_kit_reply, run->look_bytes[place], run->looks[place]);
}

static bool form_call(form_kit_run *run, size_t place) {
    run->allowed += keys_kit_call("caller01", form_calls[place].tool, form_calls[place].words) ? 1u : 0u;
    return keys_kit_reply[0] != '\0' && sha256_of(keys_kit_reply, strlen(keys_kit_reply), run->answers[place]);
}

const char *form_kit_take(form_kit_run *run, const root_config *config) {
    memset(run, 0, sizeof *run);
    if (!page_kit_start_root(config, "PAGE_BLOCKS=on\n")) return "it does not start";
    if (!page_kit_club()) return "the club is not told";
    for (size_t place = 0; place < FORM_KIT_LOOKS; place++) {
        if (!form_look(run, place)) return form_addresses[place];
    }
    for (size_t place = 0; place < FORM_KIT_CALLS; place++) {
        if (!form_call(run, place)) return form_calls[place].tool;
    }
    return page_kit_stop(&run->record) ? "served" : "it does not replay to the same states";
}

const char *form_kit_seat(rootapp *into, const rootapp_export *exported) {
    return form_kit_seat_in(into, exported, 0);
}

const char *form_kit_seat_in(rootapp *into, const rootapp_export *exported, size_t place) {
    const rootapp_host host = {.room = &club_host_rooms.rooms[place], .page_room = club_host_rooms.page_rooms[place].start,
                               .page_room_bytes = club_host_rooms.page_rooms[place].bytes};
    rootapp_state state = rootapp_begin(into, exported, &host);
    while (state == ROOTAPP_GOING) state = rootapp_turn(into);
    return state == ROOTAPP_READY ? "ready" : into->sentence;
}

static bool form_answers_same(const form_kit_run *linked, const form_kit_run *other, size_t place) {
    return other->status[place] == linked->status[place] && other->look_bytes[place] == linked->look_bytes[place] &&
           memcmp(other->looks[place], linked->looks[place], SHA256_BYTES) == 0;
}

const char *form_kit_same(const form_kit_run *linked, const form_kit_run *other) {
    size_t pages = 0;
    for (size_t place = 0; place < FORM_KIT_LOOKS; place++) {
        if (!form_answers_same(linked, other, place)) return form_addresses[place];
        pages += linked->status[place] == FORM_FOUND ? 1u : 0u;
    }
    if (pages <= FORM_KIT_LOOKS / 2) return "too few pages were found";
    if (linked->allowed <= FORM_KIT_CALLS / 2) return "too few calls of an owner were allowed";
    if (memcmp(other->answers, linked->answers, sizeof linked->answers) != 0) return "the answers to an owner differ";
    return memcmp(&other->record, &linked->record, sizeof linked->record) == 0 ? "same" : "the events or the states differ";
}
