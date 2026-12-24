#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum { PLACE_START = 1800007200, PLACE_STORY = 2 };

static posting_content_state place_state;
static const uint8_t PLACE_EVENT[CALENDAR_ID_BYTES] = {7};

static void place_open(ctest_t *test, posting_route_row rule) {
    editorial_post_drafted fact = {.event_start_utc = PLACE_START, .revision = 1, .text_bytes = 4, .channel = 1, .brand = 1,
                                   .lang = {'e', 'n'}};
    memset(&place_state, 0, sizeof place_state);
    memcpy(fact.event_id, PLACE_EVENT, sizeof fact.event_id);
    fact.post_id[0] = 9;
    CHECK(test, posting_content_kit_event(&place_state, PLACE_EVENT, PLACE_START));
    CHECK(test, posting_content_kit_post(&place_state, &fact, "Text"));
    rule.used = 1;
    rule.enabled = 1;
    rule.channel = 1;
    memcpy(rule.lang, "en", sizeof rule.lang);
    place_state.places.routes[0] = rule;
    place_state.places.route_story[0] = PLACE_STORY;
}

static bool place_rule_holds(void) {
    return posting_content_post_story_of(&place_state, place_state.posts[0].post_id, 1) != 0;
}

static void t_the_brand_of_the_event_decides_not_that_of_the_post(ctest_t *test) {
    place_open(test, (posting_route_row){.brand = 3, .kind_mask = 1});
    CHECK(test, !place_rule_holds());
    place_state.events[0].brand = 3;
    CHECK(test, place_rule_holds());
    place_state.posts[0].brand = 3;
    place_state.events[0].brand = 1;
    CHECK(test, !place_rule_holds());
}

static void t_the_kind_of_the_event_decides_not_that_of_the_post(ctest_t *test) {
    place_open(test, (posting_route_row){.brand = 1, .kind_mask = 4});
    CHECK(test, !place_rule_holds());
    place_state.events[0].kind = 2;
    CHECK(test, place_rule_holds());
    place_state.posts[0].kind = 2;
    place_state.events[0].kind = 0;
    CHECK(test, !place_rule_holds());
}

static void t_extra_brands_hold_only_for_a_rule_that_looks_at_them(ctest_t *test) {
    place_open(test, (posting_route_row){.brand = 3, .kind_mask = 1, .flags = EDITORIAL_ROUTE_EXTRA_BRANDS});
    CHECK(test, !place_rule_holds());
    place_state.events[0].extra_brands = 4;
    CHECK(test, place_rule_holds());
    place_state.places.routes[0].flags = 0;
    CHECK(test, !place_rule_holds());
}

static void t_a_rule_that_asks_for_a_name_waits_for_the_name(ctest_t *test) {
    place_open(test, (posting_route_row){.brand = 1, .kind_mask = 1, .flags = EDITORIAL_ROUTE_REQUIRE_NAMED});
    CHECK(test, !place_rule_holds());
    place_state.events[0].has_name = 1;
    CHECK(test, !place_rule_holds());
    place_state.events[0].name_len = 4;
    CHECK(test, place_rule_holds());
}

static void t_a_post_without_a_held_event_is_judged_by_its_own_words(ctest_t *test) {
    place_open(test, (posting_route_row){.brand = 3, .kind_mask = 4, .flags = EDITORIAL_ROUTE_REQUIRE_NAMED});
    place_state.posts[0].brand = 3;
    place_state.posts[0].kind = 2;
    CHECK(test, !place_rule_holds());
    place_state.events[0].used = 0;
    CHECK(test, place_rule_holds());
}

static void place_set_base(const char *base) {
    posting_route_ids address = {.present = 1, .count = 2, .channel = 1, .items = {{.kind = EDITORIAL_ROUTE_ID_CHAT, .len = 1, .value = {'x'}}}};
    size_t len = strlen(base);
    address.items[1].kind = EDITORIAL_ROUTE_ID_OTHER;
    address.items[1].len = len & UINT8_MAX;
    memcpy(address.items[1].value, base, len);
    place_state.places.channel_route_ids[0] = address;
}

static void place_open_nowhere(ctest_t *test) {
    place_open(test, (posting_route_row){.route_id = 1, .brand = 1, .kind_mask = 1});
    place_state.places.route_story[0] = 0;
    place_state.channels[0].has_desc = 1;
    place_state.channels[0].desc = (editorial_channel_desc){.channel = 1, .mode = EDITORIAL_MODE_API, .service = 1, .enabled = 1};
    CHECK(test, posting_content_kit_approve(&place_state, place_state.posts[0].post_id));
}

static void t_only_an_approved_post_of_an_api_channel_goes_nowhere(ctest_t *test) {
    const uint8_t *post_id = place_state.posts[0].post_id;
    uint16_t route_id = 7;
    place_open_nowhere(test);
    CHECK(test, posting_content_goes_nowhere(&place_state, post_id));
    CHECK(test, posting_content_has_no_place(&place_state, post_id, &route_id));
    CHECK_EQ_U64(test, route_id, 0u);
    place_state.posts[0].state = EDITORIAL_POST_DRAFT;
    CHECK(test, !posting_content_goes_nowhere(&place_state, post_id));
    place_state.posts[0].state = EDITORIAL_POST_SCHEDULED_STATE;
    CHECK(test, posting_content_goes_nowhere(&place_state, post_id));
    place_state.channels[0].desc.mode = EDITORIAL_MODE_MANUAL;
    CHECK(test, !posting_content_goes_nowhere(&place_state, post_id));
    place_state.channels[0].desc.mode = EDITORIAL_MODE_API;
    place_state.posts[0].is_live = 1;
    CHECK(test, !posting_content_goes_nowhere(&place_state, post_id));
    CHECK(test, !posting_content_goes_nowhere(NULL, post_id));
}

static void t_ids_without_a_place_name_their_route(ctest_t *test) {
    const posting_route_ids address = {.present = 1, .count = 1, .channel = 1, .route_id = 1,
                                       .items = {{.kind = EDITORIAL_ROUTE_ID_OTHER, .len = 1, .value = {'x'}}}};
    uint16_t route_id = 0;
    place_open_nowhere(test);
    place_state.places.route_slot_ids[0] = address;
    CHECK(test, posting_content_has_no_place(&place_state, place_state.posts[0].post_id, &route_id));
    CHECK_EQ_U64(test, route_id, 1u);
    place_state.places.route_slot_ids[0].items[0].kind = EDITORIAL_ROUTE_ID_CHAT;
    CHECK(test, !posting_content_has_no_place(&place_state, place_state.posts[0].post_id, &route_id));
}

static void place_open_eventless(ctest_t *test, const char *base) {
    place_open_nowhere(test);
    posting_approval_mark_no_event(place_state.posts[0].event_id);
    place_set_base(base);
    CHECK(test, posting_content_kit_approve(&place_state, place_state.posts[0].post_id));
}

static bool place_approval_holds(ctest_t *test, posting_content_approval *found) {
    CHECK(test, posting_content_approval_of(&place_state, place_state.posts[0].post_id, found));
    return found->edit_why == POSTING_APPROVAL_OK;
}

static void t_an_address_set_after_the_approval_keeps_a_post_without_an_event(ctest_t *test) {
    static posting_content_approval found;
    place_open_eventless(test, "");
    CHECK(test, place_approval_holds(test, &found));
    CHECK_EQ_U64(test, found.current.status, POSTING_CONTENT_BUTTON_NONE);
    place_set_base("https://example.test/e/");
    CHECK(test, place_approval_holds(test, &found));
    CHECK_EQ_U64(test, found.current.status, POSTING_CONTENT_BUTTON_NONE);
}

static uint8_t place_lost_why(ctest_t *test, uint16_t kind, uint8_t marks) {
    static posting_content_approval found;
    const editorial_post_stale stale = {.post_id = {9}, .revision = 1, .reason = EDITORIAL_STALE_RULE_CHANGED};
    const editorial_post_withdrawn withdrawn = {.post_id = {9}, .revision = 1, .person = 20};
    const editorial_post_rejected rejected = {.post_id = {9}, .revision = 1, .person = 20};
    const void *facts[] = {&stale, &withdrawn, &rejected};
    const uint16_t which = kind == EDITORIAL_POST_STALE ? 0u : kind == EDITORIAL_POST_WITHDRAWN ? 1u : 2u;
    const ev_selector *selector = &posting_content_module.selectors[0];
    const ev_head head = {.kind = kind, .len = sizeof withdrawn};
    place_open_eventless(test, "a");
    place_state.posts[0].setup.marks |= marks;
    place_state.posts[0].is_live = 1;
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&place_state, &head, facts[which]);
    }
    CHECK(test, posting_content_approval_of(&place_state, place_state.posts[0].post_id, &found));
    CHECK_EQ_U64(test, place_state.posts[0].has_approval, 0);
    return found.lost_why;
}

static void t_an_answer_before_the_stale_mark_keeps_the_reason(ctest_t *test) {
    CHECK_EQ_U64(test, place_lost_why(test, EDITORIAL_POST_STALE, POSTING_ROUTE_PLACE_CHANGED), POSTING_APPROVAL_SETUP_CHANGED);
    CHECK_EQ_U64(test, place_lost_why(test, EDITORIAL_POST_STALE, 0), POSTING_APPROVAL_OK);
}

static void t_a_person_who_ends_a_sent_post_gives_no_reason(ctest_t *test) {
    static const uint8_t MARKS[] = {POSTING_ROUTE_PLACE_CHANGED, POSTING_ROUTE_BASE_CHANGED, POSTING_ROUTE_ZONE_CHANGED};
    for (size_t index = 0; index < sizeof MARKS / sizeof MARKS[0]; index++) {
        CHECK_EQ_U64(test, place_lost_why(test, EDITORIAL_POST_WITHDRAWN, MARKS[index]), POSTING_APPROVAL_OK);
        CHECK_EQ_U64(test, place_lost_why(test, EDITORIAL_POST_REJECTED, MARKS[index]), POSTING_APPROVAL_OK);
    }
}

CTEST_SUITE("posting_content_place",
            {"an_answer_before_the_stale_mark_keeps_the_reason", t_an_answer_before_the_stale_mark_keeps_the_reason},
            {"a_person_who_ends_a_sent_post_gives_no_reason", t_a_person_who_ends_a_sent_post_gives_no_reason},
            {"an_address_set_after_the_approval_keeps_it", t_an_address_set_after_the_approval_keeps_a_post_without_an_event},
            {"only_an_approved_post_of_an_api_channel_goes_nowhere", t_only_an_approved_post_of_an_api_channel_goes_nowhere},
            {"ids_without_a_place_name_their_route", t_ids_without_a_place_name_their_route},
            {"the_brand_of_the_event_decides_not_that_of_the_post", t_the_brand_of_the_event_decides_not_that_of_the_post},
            {"the_kind_of_the_event_decides_not_that_of_the_post", t_the_kind_of_the_event_decides_not_that_of_the_post},
            {"extra_brands_hold_only_for_a_rule_that_looks_at_them", t_extra_brands_hold_only_for_a_rule_that_looks_at_them},
            {"a_rule_that_asks_for_a_name_waits_for_the_name", t_a_rule_that_asks_for_a_name_waits_for_the_name},
            {"a_post_without_a_held_event_is_judged_by_its_own_words", t_a_post_without_a_held_event_is_judged_by_its_own_words})
