#include <string.h>

#include "ctest/ctest.h"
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

CTEST_SUITE("posting_content_place",
            {"the_brand_of_the_event_decides_not_that_of_the_post", t_the_brand_of_the_event_decides_not_that_of_the_post},
            {"the_kind_of_the_event_decides_not_that_of_the_post", t_the_kind_of_the_event_decides_not_that_of_the_post},
            {"extra_brands_hold_only_for_a_rule_that_looks_at_them", t_extra_brands_hold_only_for_a_rule_that_looks_at_them},
            {"a_rule_that_asks_for_a_name_waits_for_the_name", t_a_rule_that_asks_for_a_name_waits_for_the_name},
            {"a_post_without_a_held_event_is_judged_by_its_own_words", t_a_post_without_a_held_event_is_judged_by_its_own_words})
