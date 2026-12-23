#include <string.h>

#include "systems/posting/system/tests/posting_walk_kit.h"

enum { PLACE_ROUTE = 7, PLACE_ROOM = 64 };

static const char PLACE_USUAL[] = "-1009998887776";
static const char PLACE_OTHER[] = "-1005556667778";

static bool place_names(const char *bytes, size_t length, const char *chat) {
    const size_t size = strlen(chat);
    for (size_t start = 0; start + size <= length; start++) {
        if (memcmp(bytes + start, chat, size) == 0) return true;
    }
    return false;
}

static void place_ids(ctest_t *test, uint16_t route_id, const char *chat) {
    static _Alignas(8) unsigned char room[sizeof(editorial_route_ids_set) + PLACE_ROOM];
    const size_t length = strlen(chat);
    editorial_route_ids_set ids = {.route_id = route_id, .channel = walk_now()->channel};
    if (length > 0) {
        ids.id_count = 1;
        ids.kinds[0] = EDITORIAL_ROUTE_ID_CHAT;
        ids.len_0 = sizeof PLACE_USUAL - 1u;
    }
    memcpy(room, &ids, sizeof ids);
    memcpy(room + sizeof ids, chat, length);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_ROUTE_IDS_SET, room, (uint32_t)(sizeof ids + length)), EVSTEP_DONE);
}

bool walk_is_approved_for_here(void) {
    const walk_world *world = walk_now();
    return world->place == WALK_PLACE_NONE || world->place == world->approved_place;
}

const char *walk_chat_of(uint8_t place) {
    return place == WALK_PLACE_OTHER ? PLACE_OTHER : PLACE_USUAL;
}

bool walk_place_changes(ctest_t *test) {
    walk_world *world = walk_now();
    if (world->channel != WALK_TELEGRAM || world->place == WALK_PLACE_NONE) return false;
    world->place = world->place == WALK_PLACE_USUAL ? WALK_PLACE_OTHER : WALK_PLACE_USUAL;
    if (walk_online() > 0 || world->lost_count > 0 || world->call.is_open != 0) world->has_moved = 1;
    approval_kit_set_place(test, walk_chat_of(world->place));
    return true;
}

bool walk_place_goes_away(ctest_t *test) {
    walk_world *world = walk_now();
    if (world->channel != WALK_TELEGRAM || world->place == WALK_PLACE_NONE) return false;
    world->place = WALK_PLACE_NONE;
    place_ids(test, 0, "");
    return true;
}

bool walk_place_on_a_wrong_route(ctest_t *test) {
    const editorial_route_set route = {.route_id = PLACE_ROUTE, .channel = walk_now()->channel, .brand = 1, .enabled = 1, .lang = {'e', 'n'}};
    if (walk_now()->place != WALK_PLACE_NONE) return false;
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_ROUTE_SET, &route, sizeof route), EVSTEP_DONE);
    place_ids(test, PLACE_ROUTE, PLACE_USUAL);
    return true;
}

bool walk_place_is_set(ctest_t *test) {
    if (walk_now()->place != WALK_PLACE_NONE) return false;
    walk_now()->place = WALK_PLACE_USUAL;
    approval_kit_set_place(test, PLACE_USUAL);
    return true;
}

bool walk_is_main_chat(const char *bytes, size_t length) {
    return place_names(bytes, length, PLACE_USUAL) || place_names(bytes, length, PLACE_OTHER);
}

void walk_judge_place(const walk_call *call, const walk_message *message, const char *bytes, size_t length) {
    const walk_world *world = walk_now();
    const char *chat = walk_chat_of(message != NULL ? message->place : world->approved_place);
    if (world->channel != WALK_TELEGRAM || place_names(bytes, length, chat)) return;
    if (message != NULL) walk_note(WALK_RULE_DELETED_UNASKED, "a call for a live message goes to another chat", "");
    else if (call->method == WALK_SEND) walk_note(WALK_RULE_SHOWN, "a post goes to another chat than the approved one", "");
}
