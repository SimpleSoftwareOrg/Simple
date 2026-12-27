#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_place_kit.h"

enum { PLACE_BRAND = 3, PLACE_BRAND_BIT = 4 };

static void place_draft_by_extra_brand(ctest_t *test) {
    editorial_route_set rule = place_kit_rule(PLACE_BRAND, EDITORIAL_ROUTE_EXTRA_BRANDS);
    approval_kit_open(test, 1, 0);
    place_kit_ids(test, 0, PLACE_KIT_MAIN);
    place_kit_ids(test, 1, PLACE_KIT_OWN);
    place_kit_drafting_on(test, 1);
    place_kit_route(test, &rule);
    place_kit_event(test, 1, PLACE_BRAND_BIT, 0);
}

static void place_approve_and_run(ctest_t *test) {
    CHECK(test, place_kit_drafted_approve(test));
    CHECK(test, place_kit_drafted_schedule(test));
    approval_kit_run_to_call(test);
}

static void t_an_extra_brand_goes_to_the_place_of_its_rule(ctest_t *test) {
    place_draft_by_extra_brand(test);
    place_approve_and_run(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, place_kit_went_to(PLACE_KIT_OWN));
    CHECK(test, !place_kit_went_to(PLACE_KIT_MAIN));
}

static void t_an_extra_brand_takes_the_form_of_its_rule(ctest_t *test) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t event_id[EDITORIAL_ID_BYTES];
    place_draft_by_extra_brand(test);
    posting_bench_id(event_id, 0x20u, APPROVAL_KIT_EVENT);
    CHECK(test, drafting_post_id(event_id, 1, "en", post_id));
    CHECK_EQ_I64(test, e2e_set_route_story(approval_kit_bench(), 1, 1, 1), EVSTEP_DONE);
    CHECK_EQ_U64(test, posting_content_post_story_of(posting_bench_content(approval_kit_bench()), post_id, 1), 1);
}

CTEST_SUITE("posting_place_system",
            {"an_extra_brand_goes_to_the_place_of_its_rule", t_an_extra_brand_goes_to_the_place_of_its_rule},
            {"an_extra_brand_takes_the_form_of_its_rule", t_an_extra_brand_takes_the_form_of_its_rule})
