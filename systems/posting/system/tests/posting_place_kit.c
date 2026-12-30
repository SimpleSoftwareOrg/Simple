#include "systems/posting/system/tests/posting_kit_checks.h"
#include "rt/require.h"
#include "systems/posting/system/tests/posting_place_kit.h"

#include <stdio.h>
#include <string.h>

#include "systems/venue/calendar/catalog/calendar_catalog.h"

enum { PLACE_KIT_ROOM = 256, PLACE_KIT_NAME = 4 };

const char PLACE_KIT_MAIN[] = "-1009998887776";
const char PLACE_KIT_OWN[] = "-1001112223334";
const char PLACE_KIT_OTHER[] = "-1005556667778";

static _Alignas(8) unsigned char place_kit_room[PLACE_KIT_ROOM];

editorial_route_set place_kit_rule(uint8_t brand, uint8_t flags) {
    return (editorial_route_set){.route_id = 1, .channel = 1, .brand = brand, .kind_mask = 1, .enabled = 1,
                                 .lang = {'e', 'n'}, .flags = flags};
}

void place_kit_route(ctest_t *test, const editorial_route_set *rule) {
    posting_kit_i64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_ROUTE_SET, rule, sizeof *rule), EVSTEP_DONE, __LINE__);
}

void place_kit_ids(ctest_t *test, uint16_t route_id, const char *value) {
    editorial_route_ids_set ids = {.route_id = route_id, .channel = 1};
    size_t len = strlen(value);
    posting_kit_true(test, len <= EDITORIAL_ROUTE_ID_BYTES_MAX, __LINE__);
    if (len > 0) ids.id_count = 1;
    if (len > 0) ids.kinds[0] = EDITORIAL_ROUTE_ID_CHAT;
    memcpy(&ids.len_0, &len, sizeof ids.len_0);
    memcpy(place_kit_room, &ids, sizeof ids);
    memcpy(place_kit_room + sizeof ids, value, len);
    posting_kit_i64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_ROUTE_IDS_SET, place_kit_room,
                                          posting_kit_u32(sizeof ids + len)), EVSTEP_DONE, __LINE__);
}

void place_kit_event(ctest_t *test, uint8_t brand, uint8_t extra_brands, uint8_t kind) {
    calendar_event_set event = {.start_utc = APPROVAL_KIT_START, .end_utc = APPROVAL_KIT_START + 7200, .brand = brand,
                                .extra_brands = extra_brands, .status = 1, .kind = kind};
    posting_bench_id(event.event_id, 0x20u, APPROVAL_KIT_EVENT);
    posting_kit_i64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event),
                 EVSTEP_DONE, __LINE__);
}

void place_kit_drafting_on(ctest_t *test, uint8_t enabled) {
    editorial_channel_set channel = {.channel = 1, .mode = 1, .enabled = enabled, .lang_count = 1,
                                     .name_bytes = PLACE_KIT_NAME};
    memcpy(place_kit_room, &channel, sizeof channel);
    memcpy(place_kit_room + sizeof channel, "chan", PLACE_KIT_NAME);
    posting_kit_i64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_SET, place_kit_room,
                                          sizeof channel + PLACE_KIT_NAME), EVSTEP_DONE, __LINE__);
}

static void place_kit_post_hex(char out[2u * EDITORIAL_ID_BYTES + 1u]) {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    uint8_t post_id[EDITORIAL_ID_BYTES] = {0};
    posting_bench_id(event_id, 0x20u, APPROVAL_KIT_EVENT);
    rigor_require(drafting_post_id(event_id, 1, "en", post_id));
    for (size_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        (void)snprintf(out + 2u * index, 3, "%02x", post_id[index]);
    }
}

bool place_kit_drafted_tool(ctest_t *test, uint16_t tool, const char *more) {
    static char args[512];
    char post_hex[2u * EDITORIAL_ID_BYTES + 1u];
    int written;
    place_kit_post_hex(post_hex);
    written = snprintf(args, sizeof args, "{\"post_id\":\"%s\"%s}", post_hex, more);
    posting_kit_true(test, written > 0 && (size_t)written < sizeof args, __LINE__);
    return approval_kit_tool(test, tool, args);
}

bool place_kit_drafted_approve(ctest_t *test) {
    static const char label[] = "content_hash: ";
    char more[96];
    const char *found;
    posting_kit_true(test, place_kit_drafted_tool(test, POSTING_TOOL_SHOW, ""), __LINE__);
    found = strstr(approval_kit_reply(), label);
    if (found == NULL) return false;
    (void)snprintf(more, sizeof more, ",\"content_hash\":\"%.64s\"", found + strlen(label));
    return place_kit_drafted_tool(test, POSTING_TOOL_APPROVE, more);
}

bool place_kit_drafted_schedule(ctest_t *test) {
    char more[48];
    (void)snprintf(more, sizeof more, ",\"due_utc\":%lld", (long long)PLACE_KIT_SOON);
    return place_kit_drafted_tool(test, POSTING_TOOL_SCHEDULE, more);
}

bool place_kit_went_to(const char *value) {
    return e2e_area_has_request_text(approval_kit_bench(), value);
}
