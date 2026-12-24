#include <stdio.h>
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
    world->has_moved = 1;
    world->place = world->place == WALK_PLACE_USUAL ? WALK_PLACE_OTHER : WALK_PLACE_USUAL;
    approval_kit_set_place(test, walk_chat_of(world->place));
    return true;
}

bool walk_place_goes_away(ctest_t *test) {
    walk_world *world = walk_now();
    if (world->channel != WALK_TELEGRAM || world->place == WALK_PLACE_NONE) return false;
    world->has_moved = 1;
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

static bool place_holds(const posting_route_ids *ids, const char *chat) {
    const size_t length = strlen(chat);
    for (uint8_t index = 0; index < ids->count && index < POSTING_ROUTE_IDS; index++) {
        const posting_route_id *item = &ids->items[index];
        if (item->kind == EDITORIAL_ROUTE_ID_CHAT && item->len == length && memcmp(item->value, chat, length) == 0) return true;
    }
    return false;
}

static bool place_has_arrived(char letter) {
    const posting_route_table *table = &posting_bench_content(approval_kit_bench())->places;
    const posting_route_ids *ids = &table->channel_route_ids[walk_now()->channel - 1u];
    if (walk_now()->channel != WALK_TELEGRAM) return true;
    if (walk_now()->place != WALK_PLACE_NONE) return place_holds(ids, walk_chat_of(walk_now()->place));
    if (ids->count != 0) return false;
    for (uint32_t index = 0; index < POSTING_ROUTE_ROUTES; index++) {
        const posting_route_ids *own = &table->route_slot_ids[index];
        if (own->route_id == PLACE_ROUTE && place_holds(own, PLACE_USUAL)) return true;
    }
    return letter != 'G';
}

static bool place_sender_has_arrived(uint8_t mode) {
    const walk_world *world = walk_now();
    const chan_sync_book *book = posting_bench_sync(approval_kit_bench());
    const chan_sync_channel *sender = &book->channels[world->channel - 1u];
    const bool is_half = walk_setting_is_on('D') || world->behind != 0;
    if ((sender->switch_on == 0) != walk_setting_is_on('o') || sender->flags != world->flags || (!is_half && sender->mode != mode)) return false;
    return world->twin.is_there == 0 || (book->channels[WALK_TWIN_CHANNEL - 1].switch_on == 0) == (world->twin.is_off != 0);
}

static bool place_channel_has_arrived(void) {
    const walk_world *world = walk_now();
    const uint8_t usual = walk_setting_is_on('D') ? EDITORIAL_MODE_DESK : EDITORIAL_MODE_API;
    const uint8_t mode = world->is_by_hand != 0 ? EDITORIAL_MODE_MANUAL : usual;
    posting_content_channel channel;
    if (!posting_content_channel_of(posting_bench_content(approval_kit_bench()), world->channel, &channel)) return false;
    return channel.desc.flags == world->flags && (world->behind == 'H' || channel.mode == mode) && place_sender_has_arrived(mode);
}

static const posting_content_event *place_event(void) {
    const posting_content_state *state = posting_bench_content(approval_kit_bench());
    uint8_t event_id[EDITORIAL_ID_BYTES];
    posting_bench_id(event_id, 0x20u, APPROVAL_KIT_EVENT);
    for (uint32_t index = 0; index < POSTING_CONTENT_EVENTS_CAP; index++) {
        if (state->events[index].used != 0 && memcmp(state->events[index].event_id, event_id, sizeof event_id) == 0) return &state->events[index];
    }
    return NULL;
}

static bool place_event_has_arrived(void) {
    const walk_world *world = walk_now();
    const posting_content_event *event = place_event();
    char name[32] = "Winter Show";
    if (world->status == WALK_REMOVED) return event == NULL || event->has_core == 0;
    if (event == NULL || event->start_utc != world->start_utc || event->status != world->status) return false;
    if (world->names > 0) (void)snprintf(name, sizeof name, "Winter Show %u", (unsigned)world->names);
    return event->name_len == strlen(name) && memcmp(event->name, name, strlen(name)) == 0;
}

bool walk_has_arrived(char letter) {
    return place_has_arrived(letter) && place_channel_has_arrived() && place_event_has_arrived();
}
