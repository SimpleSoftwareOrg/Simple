#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/sent_place/sent_place.h"

static posting_content_state place_state;
static publications_record place_record;
static const sent_place_source PLACE_SOURCE = {.content = &place_state};

static void place_id(const char *value, uint8_t kind) {
    posting_route_ids *ids = &place_state.places.channel_route_ids[0];
    size_t bytes = strlen(value);
    *ids = (posting_route_ids){.present = 1u, .count = 1u, .channel = 1u};
    ids->items[0].kind = kind;
    memcpy(&ids->items[0].len, &bytes, sizeof ids->items[0].len);
    memcpy(ids->items[0].value, value, bytes);
}

static void place_sent_to(ctest_t *test, const char *value, uint8_t kind) {
    posting_content_approval found;
    memset(&place_state, 0, sizeof place_state);
    memset(&place_record, 0, sizeof place_record);
    place_record.channel = 1u;
    place_record.post_id[0] = 0x10u;
    place_record.pub_id[0] = 0x30u;
    place_state.posts[0].used = 1u;
    place_state.posts[0].channel = 1u;
    place_state.posts[0].brand = 1u;
    place_state.places.routes[0] = (posting_route_row){.route_id = 1u, .channel = 1u, .brand = 1u, .kind_mask = 1u, .enabled = 1u, .used = 1u};
    memcpy(place_state.posts[0].post_id, place_record.post_id, EDITORIAL_ID_BYTES);
    place_state.pubs[0] = (posting_content_pub){.used = 1u, .channel = 1u, .order = 5u};
    memcpy(place_state.pubs[0].pub_id, place_record.pub_id, EDITORIAL_ID_BYTES);
    memcpy(place_state.pubs[0].post_id, place_record.post_id, EDITORIAL_ID_BYTES);
    place_id(value, kind);
    CHECK(test, posting_content_approval_of(&place_state, place_record.post_id, &found));
    place_state.posts[0].setup.route = found.route;
    place_state.pubs[0].sent.place = place_state.places.channel_route_ids[0];
    place_state.pubs[0].sent.known = POSTING_BOOK_SENT_PLACE;
}

static void t_place_holds_until_the_route_names_another(ctest_t *test) {
    place_sent_to(test, "-1009998887776", EDITORIAL_ROUTE_ID_CHAT);
    CHECK(test, sent_place_holds(&PLACE_SOURCE, &place_record));
    place_id("-1005556667778", EDITORIAL_ROUTE_ID_CHAT);
    CHECK(test, !sent_place_holds(&PLACE_SOURCE, &place_record));
    place_id("-1009998887776", EDITORIAL_ROUTE_ID_CHAT);
    CHECK(test, sent_place_holds(&PLACE_SOURCE, &place_record));
}

static void t_place_is_gone_with_its_route(ctest_t *test) {
    place_sent_to(test, "-1009998887776", EDITORIAL_ROUTE_ID_CHAT);
    place_state.places.routes[0].enabled = 0;
    CHECK(test, !sent_place_holds(&PLACE_SOURCE, &place_record));
}

static void t_place_of_an_unknown_publication_never_holds(ctest_t *test) {
    place_sent_to(test, "-1009998887776", EDITORIAL_ROUTE_ID_CHAT);
    CHECK(test, !sent_place_holds(&(sent_place_source){0}, &place_record) && !sent_place_holds(&PLACE_SOURCE, NULL));
    place_record.channel = 2u;
    CHECK(test, !sent_place_holds(&PLACE_SOURCE, &place_record));
    place_record.channel = 1u;
    place_state.pubs[0].sent.known = 0;
    CHECK_EQ_U64(test, sent_place_stands(&PLACE_SOURCE, &place_record), SENT_PLACE_UNKNOWN);
    place_state.pubs[0].sent.known = POSTING_BOOK_SENT_PLACE;
    CHECK(test, sent_place_holds(&PLACE_SOURCE, &place_record));
    place_record.pub_id[0] = 0x31u;
    CHECK(test, !sent_place_holds(&PLACE_SOURCE, &place_record));
    place_record.post_id[0] = 0x11u;
    CHECK(test, !sent_place_holds(&PLACE_SOURCE, &place_record));
}

static void t_place_names_the_id_of_its_service(ctest_t *test) {
    static const message_number_service services[] = {MESSAGE_NUMBER_BOT, MESSAGE_NUMBER_FEED, MESSAGE_NUMBER_BUSINESS};
    static const uint8_t kinds[] = {EDITORIAL_ROUTE_ID_CHAT, EDITORIAL_ROUTE_ID_PAGE, EDITORIAL_ROUTE_ID_ACCOUNT};
    message_number_place place;
    for (size_t index = 0; index < sizeof services / sizeof services[0]; index++) {
        place_sent_to(test, "100001", kinds[index]);
        CHECK(test, sent_place_of(&PLACE_SOURCE, &place_record, services[index], &place));
        CHECK(test, core_str_eq(place.home, core_str_from_cstr("100001")) && place.is_unknown == 0);
    }
    place_sent_to(test, "100001", EDITORIAL_ROUTE_ID_ACCOUNT);
    CHECK(test, sent_place_of(&PLACE_SOURCE, &place_record, MESSAGE_NUMBER_BOT, &place) && place.is_unknown == 1u);
    place_id("100002", EDITORIAL_ROUTE_ID_ACCOUNT);
    CHECK(test, !sent_place_of(&PLACE_SOURCE, &place_record, MESSAGE_NUMBER_BUSINESS, &place));
    CHECK(test, place.is_unknown == 0 && core_str_eq(place.home, core_str_from_cstr("100001")));
    place_state.pubs[0].sent.known = 0;
    CHECK(test, !sent_place_of(&PLACE_SOURCE, &place_record, MESSAGE_NUMBER_BUSINESS, &place) && place.is_unknown == 1u);
}

static void t_place_an_approval_for_another_does_not_move_a_message(ctest_t *test) {
    place_sent_to(test, "-1009998887776", EDITORIAL_ROUTE_ID_CHAT);
    place_state.posts[0].setup.route.place[0] ^= 1u;
    place_state.posts[0].setup.marks = POSTING_ROUTE_PLACE_CHANGED;
    CHECK_EQ_U64(test, sent_place_stands(&PLACE_SOURCE, &place_record), SENT_PLACE_HOLDS);
    place_id("-1005556667778", EDITORIAL_ROUTE_ID_CHAT);
    CHECK_EQ_U64(test, sent_place_stands(&PLACE_SOURCE, &place_record), SENT_PLACE_MOVED);
    place_state.pubs[0].used = 0;
    CHECK_EQ_U64(test, sent_place_stands(&PLACE_SOURCE, &place_record), SENT_PLACE_UNKNOWN);
}

static void t_place_says_when_it_was_changed(ctest_t *test) {
    static posting_content_approval found;
    memset(&found, 0, sizeof found);
    found.marks = POSTING_ROUTE_PLACE_CHANGED;
    found.place_changed_us = 5000000;
    CHECK_EQ_I64(test, sent_place_changed_utc(SENT_PLACE_MOVED, &found), 5);
    CHECK_EQ_I64(test, sent_place_changed_utc(SENT_PLACE_HOLDS, &found), 0);
    found.marks = 0;
    CHECK_EQ_I64(test, sent_place_changed_utc(SENT_PLACE_MOVED, &found), 0);
}

static void t_place_every_stand_has_its_own_words(ctest_t *test) {
    CHECK_EQ_STR(test, sent_place_why(SENT_PLACE_MOVED), "this channel has another destination since then");
    CHECK_EQ_STR(test, sent_place_why(SENT_PLACE_UNKNOWN), "Simple no longer knows where this message was sent");
}

static void t_place_channel_can_only_through_its_api(ctest_t *test) {
    posting_content_channel *slot = &place_state.channels[0];
    memset(&place_state, 0, sizeof place_state);
    CHECK(test, !sent_place_channel_can(&place_state, 1u, EDITORIAL_CHAN_CAN_DELETE));
    slot->has_desc = 1u;
    slot->desc.mode = EDITORIAL_MODE_API;
    slot->desc.flags = EDITORIAL_CHAN_CAN_DELETE;
    CHECK(test, sent_place_channel_can(&place_state, 1u, EDITORIAL_CHAN_CAN_DELETE));
    CHECK(test, !sent_place_channel_can(&place_state, 1u, EDITORIAL_CHAN_CAN_EDIT));
    slot->desc.mode = EDITORIAL_MODE_MANUAL;
    CHECK(test, !sent_place_channel_can(&place_state, 1u, EDITORIAL_CHAN_CAN_DELETE));
    CHECK(test, !sent_place_channel_can(&place_state, 0u, EDITORIAL_CHAN_CAN_DELETE));
    CHECK(test, !sent_place_channel_can(&place_state, EDITORIAL_CHANNELS_MAX + 1u, EDITORIAL_CHAN_CAN_DELETE));
    CHECK(test, !sent_place_channel_can(NULL, 1u, EDITORIAL_CHAN_CAN_DELETE));
}

CTEST_SUITE("sent_place",
            {"holds_until_the_route_names_another", t_place_holds_until_the_route_names_another},
            {"is_gone_with_its_route", t_place_is_gone_with_its_route},
            {"of_an_unknown_publication_never_holds", t_place_of_an_unknown_publication_never_holds},
            {"an_approval_for_another_does_not_move_a_message", t_place_an_approval_for_another_does_not_move_a_message},
            {"says_when_it_was_changed", t_place_says_when_it_was_changed},
            {"every_stand_has_its_own_words", t_place_every_stand_has_its_own_words},
            {"names_the_id_of_its_service", t_place_names_the_id_of_its_service},
            {"channel_can_only_through_its_api", t_place_channel_can_only_through_its_api})
