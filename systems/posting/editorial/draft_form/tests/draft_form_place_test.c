#include <string.h>

#include "systems/posting/editorial/draft_form/tests/draft_form_check.h"

enum { PLACE_CHANNEL = 3, PLACE_ROUTE = 9 };

static posting_content_state place_content;
static draft_form_aim place_aim;
static posting_route_change place_change;
static posting_route_form place_form;

static void place_open(void) {
    posting_route_row *route = &place_content.places.routes[PLACE_ROUTE - 1];
    draft_form_kit_open(0);
    memset(&place_content, 0, sizeof place_content);
    *route = (posting_route_row){.route_id = PLACE_ROUTE, .channel = PLACE_CHANNEL, .brand = 1u, .kind_mask = 1u,
                                 .enabled = 1u, .used = 1u, .lang = {'e', 'n'}};
    draft_form_kit_now.event.brand = 1u;
    place_content.has_zone = 1u;
    memcpy(&place_content.zone, &draft_form_kit_now.zone, sizeof place_content.zone);
    place_change = (posting_route_change){.form = &place_form};
    place_form = (posting_route_form){.route_id = PLACE_ROUTE, .channel = PLACE_CHANNEL, .enabled = 1u, .image_max = 4u,
                                      .parts = EDITORIAL_FORM_PART_TITLE | EDITORIAL_FORM_PART_DATE};
    place_aim = (draft_form_aim){.event = &draft_form_kit_now.event, .content = &place_content, .change = &place_change,
                                 .channel = PLACE_CHANNEL, .lang = {'e', 'n'}};
}

static void place_text_is(ctest_t *test, const char *expected) {
    draft_form_kit *kit = &draft_form_kit_now;
    CHECK_EQ_I64(test, draft_form_build_for(&place_aim, &kit->room, &kit->draft), DRAFT_FORM_READY);
    CHECK_EQ_MEM(test, kit->room.text, kit->draft.text_bytes, expected, strlen(expected));
}

static void test_the_form_of_the_events_route_is_used(ctest_t *test) {
    place_open();
    place_text_is(test, "8.11 | 18:00\nLantern Night");
    CHECK_EQ_I64(test, draft_form_check_for(&place_aim), DRAFT_FORM_READY);
}

static void test_no_other_route_lends_its_form(ctest_t *test) {
    static char today[EDITORIAL_TEXT_MAX];
    draft_form_kit *kit = &draft_form_kit_now;
    uint16_t bytes;
    place_open();
    kit->request.form = NULL;
    CHECK_EQ_I64(test, draft_form_kit_build(), DRAFT_FORM_READY);
    bytes = kit->draft.text_bytes;
    memcpy(today, kit->room.text, bytes);
    place_aim.channel = PLACE_CHANNEL + 1;
    CHECK_EQ_I64(test, draft_form_build_for(&place_aim, &kit->room, &kit->draft), DRAFT_FORM_READY);
    CHECK_EQ_MEM(test, kit->room.text, kit->draft.text_bytes, today, bytes);
    place_open();
    place_aim.content = NULL;
    CHECK_EQ_I64(test, draft_form_build_for(&place_aim, &kit->room, &kit->draft), DRAFT_FORM_READY);
    CHECK_EQ_MEM(test, kit->room.text, kit->draft.text_bytes, today, bytes);
}

static void test_a_zone_just_heard_counts_at_once(ctest_t *test) {
    posting_zone_setting later = draft_form_kit_now.zone;
    uint8_t before[EDITORIAL_HASH_BYTES];
    uint8_t after[EDITORIAL_HASH_BYTES];
    place_open();
    later = draft_form_kit_now.zone;
    later.std_offset_s = 10800;
    CHECK(test, draft_form_source_hash_for(&place_aim, before));
    place_aim.zone = &later;
    place_text_is(test, "8.11 | 19:00\nLantern Night");
    CHECK(test, draft_form_source_hash_for(&place_aim, after));
    CHECK(test, memcmp(before, after, sizeof before) != 0);
    place_content.has_zone = 0;
    place_text_is(test, "8.11 | 19:00\nLantern Night");
    place_aim.zone = NULL;
    CHECK_EQ_I64(test, draft_form_check_for(&place_aim), DRAFT_FORM_NO_TIME);
}

static void test_the_channel_of_the_route_limits_the_draft(ctest_t *test) {
    posting_content_channel *slot;
    place_open();
    slot = &place_content.channels[PLACE_CHANNEL - 1];
    slot->has_desc = 1u;
    slot->desc = (editorial_channel_desc){.channel = PLACE_CHANNEL, .service = 3u, .text_max_chars = 25u,
                                          .caption_max_chars = 25u, .image_max = 1u};
    CHECK_EQ_I64(test, draft_form_check_for(&place_aim), DRAFT_FORM_TOO_LONG);
    slot->desc.text_max_chars = 26u;
    CHECK_EQ_I64(test, draft_form_check_for(&place_aim), DRAFT_FORM_READY);
    draft_form_kit_image_add("portrait", 1u);
    draft_form_kit_image_add("square", 2u);
    slot->desc.caption_max_chars = 26u;
    place_text_is(test, "8.11 | 18:00\nLantern Night");
    CHECK_EQ_U64(test, draft_form_kit_now.draft.image_count, 1u);
}

static void test_a_missing_aim_is_refused(ctest_t *test) {
    draft_form_kit *kit = &draft_form_kit_now;
    uint8_t hash[EDITORIAL_HASH_BYTES];
    place_open();
    CHECK_EQ_I64(test, draft_form_check_for(NULL), DRAFT_FORM_BAD_REQUEST);
    CHECK_EQ_I64(test, draft_form_build_for(NULL, &kit->room, &kit->draft), DRAFT_FORM_BAD_REQUEST);
    CHECK(test, !draft_form_source_hash_for(NULL, hash));
    CHECK_EQ_U64(test, draft_form_used_fields_for(NULL, 1u), 0u);
    place_aim.event = NULL;
    CHECK_EQ_I64(test, draft_form_check_for(&place_aim), DRAFT_FORM_BAD_REQUEST);
}

CTEST_SUITE("draft_form_place",
            {"the_form_of_the_events_route_is_used", test_the_form_of_the_events_route_is_used},
            {"no_other_route_lends_its_form", test_no_other_route_lends_its_form},
            {"a_zone_just_heard_counts_at_once", test_a_zone_just_heard_counts_at_once},
            {"the_channel_of_the_route_limits_the_draft", test_the_channel_of_the_route_limits_the_draft},
            {"a_missing_aim_is_refused", test_a_missing_aim_is_refused})
