#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    COMPLETE_CHANNELS = 5,
    COMPLETE_ONE_PICTURE = 4,
    COMPLETE_SOON = POSTING_BENCH_START_UTC + 50
};

static const char COMPLETE_OTHER_PLACE[] = "https://other.example.test/";
static const char COMPLETE_NO_ADDRESS[] =
    "a picture has no address under the picture base, so the post would go out without it. Change the pictures with edit,"
    " then approve, then schedule.";
static const char COMPLETE_TWO_OF_ONE[] =
    "the post has 2 pictures, but its channel sends at most 1 in one post. Change the pictures with edit, then approve, then"
    " schedule.";

static void complete_nothing_goes_out(ctest_t *test) {
    approval_kit_run_to_call(test);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
}

static void t_two_pictures_never_go_out_as_one(ctest_t *test) {
    for (uint8_t channel = 1; channel <= COMPLETE_ONE_PICTURE; channel++) {
        approval_kit_open(test, channel, 0);
        approval_kit_schedule_pictures(test, channel, 2, COMPLETE_SOON);
        complete_nothing_goes_out(test);
    }
}

static void t_a_picture_outside_the_base_stops_every_channel(ctest_t *test) {
    for (uint8_t channel = 1; channel <= COMPLETE_CHANNELS; channel++) {
        approval_kit_open(test, channel, 0);
        approval_kit_schedule(test, channel, COMPLETE_SOON);
        CHECK_EQ_I64(test, e2e_set_image_base(approval_kit_bench(), COMPLETE_OTHER_PLACE), EVSTEP_DONE);
        complete_nothing_goes_out(test);
    }
}

static void complete_is_not_approved(ctest_t *test, const char *reason) {
    CHECK(test, !approval_kit_approve(test));
    CHECK(test, approval_kit_says("Not approved: "));
    CHECK(test, approval_kit_says(reason));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_APPROVED), 0);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("cannot go out: "));
    CHECK(test, approval_kit_says(reason));
}

static void t_approve_names_the_number_of_pictures(ctest_t *test) {
    for (uint8_t channel = 1; channel <= COMPLETE_ONE_PICTURE; channel++) {
        approval_kit_open(test, channel, 0);
        approval_kit_draft_pictures(test, channel, 2);
        complete_is_not_approved(test, COMPLETE_TWO_OF_ONE);
    }
}

static void t_approve_names_a_picture_without_an_address(ctest_t *test) {
    for (uint8_t channel = 1; channel <= COMPLETE_CHANNELS; channel++) {
        approval_kit_open(test, channel, 0);
        approval_kit_draft(test, channel);
        CHECK_EQ_I64(test, e2e_set_image_base(approval_kit_bench(), COMPLETE_OTHER_PLACE), EVSTEP_DONE);
        complete_is_not_approved(test, COMPLETE_NO_ADDRESS);
    }
}

static void t_schedule_names_a_picture_that_lost_its_address(ctest_t *test) {
    approval_kit_open(test, 1, 0);
    approval_kit_draft(test, 1);
    CHECK(test, approval_kit_approve(test));
    CHECK_EQ_I64(test, e2e_set_image_base(approval_kit_bench(), COMPLETE_OTHER_PLACE), EVSTEP_DONE);
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    CHECK(test, approval_kit_says("Not planned: "));
    CHECK(test, approval_kit_says(COMPLETE_NO_ADDRESS));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("not sent: "));
    CHECK(test, approval_kit_says(COMPLETE_NO_ADDRESS));
    complete_nothing_goes_out(test);
}

static void t_a_story_has_one_picture_and_a_feed_post_three(ctest_t *test) {
    approval_kit_open(test, 5, 8 | 32);
    approval_kit_draft_pictures(test, 5, 3);
    CHECK_EQ_I64(test, e2e_set_route(approval_kit_bench(), 1, 5, "en"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route_story(approval_kit_bench(), 1, 5, 1), EVSTEP_DONE);
    complete_is_not_approved(test, "the post has 3 pictures, but its channel sends at most 1 in one post.");
    CHECK_EQ_I64(test, e2e_set_route_story(approval_kit_bench(), 1, 5, 0), EVSTEP_DONE);
    CHECK(test, approval_kit_approve(test));
}

CTEST_SUITE("posting_complete_system",
            {"two_pictures_never_go_out_as_one", t_two_pictures_never_go_out_as_one},
            {"a_picture_outside_the_base_stops_every_channel", t_a_picture_outside_the_base_stops_every_channel},
            {"approve_names_the_number_of_pictures", t_approve_names_the_number_of_pictures},
            {"approve_names_a_picture_without_an_address", t_approve_names_a_picture_without_an_address},
            {"schedule_names_a_picture_that_lost_its_address", t_schedule_names_a_picture_that_lost_its_address},
            {"a_story_has_one_picture_and_a_feed_post_three", t_a_story_has_one_picture_and_a_feed_post_three})
