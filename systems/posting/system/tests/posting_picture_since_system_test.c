#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_picture/chan_picture.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/system/tests/posting_since_kit.h"

static void since_story_unused_after_the_yes(ctest_t *test, bool is_composed) {
    const int64_t written = since_open(test, is_composed);
    since_wait(test);
    composed_kit_schedule(test, SINCE_DUE);
    since_wait(test);
    since_wait(test);
    since_list(test, SINCE_OLD, SINCE_WIDE);
    since_run(test, 1, SINCE_PHOTO);
    since_check_asked_from(test, written);
}

static void since_story_there_and_back(ctest_t *test, bool is_composed) {
    (void)since_open(test, is_composed);
    since_wait(test);
    composed_kit_schedule(test, SINCE_DUE);
    since_wait(test);
    since_list(test, SINCE_OTHER, NULL);
    e2e_drain_editorial(approval_kit_bench(), 1u);
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_STALE_STATE);
    since_wait(test);
    since_list(test, SINCE_OLD, NULL);
    since_run(test, 0, NULL);
    CHECK_EQ_U64(test, since_count("bytes=0-0"), 0);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
}

static void since_story_shown_then_approved(ctest_t *test, bool is_composed) {
    char shown[65] = {0};
    const int64_t written = since_open(test, is_composed);
    since_show(test, shown);
    since_wait(test);
    since_wait(test);
    since_list(test, SINCE_OLD, SINCE_WIDE);
    since_wait(test);
    since_approve_what_was_shown(test, shown);
    since_run(test, 1, SINCE_PHOTO);
    since_check_asked_from(test, written);
}

static void since_story_replaced_and_back(ctest_t *test, bool is_composed) {
    char shown[65] = {0};
    const int64_t written = since_open(test, is_composed);
    since_show(test, shown);
    since_step_list(test, SINCE_OTHER);
    since_step_list(test, SINCE_OLD);
    since_finish_shown(test, shown, written);
}

static void since_story_second_set_again(ctest_t *test, bool is_composed) {
    const uint16_t kind = is_composed ? EDITORIAL_POST_IMAGES_SET : POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET;
    char shown[65] = {0};
    int64_t first_utc;
    (void)since_open(test, is_composed);
    since_step_list(test, SINCE_OTHER);
    first_utc = since_time_of_last(kind);
    since_show(test, shown);
    since_step_list(test, SINCE_THIRD);
    since_step_list(test, SINCE_OTHER);
    since_finish_shown(test, shown, first_utc);
}

static void t_since_emptied_and_back(ctest_t *test) {
    char shown[65] = {0};
    const int64_t written = since_open(test, false);
    since_show(test, shown);
    since_empty_the_list(test);
    since_step_list(test, SINCE_OLD);
    since_finish_shown(test, shown, written);
}

static void t_since_restart_between_the_lists(ctest_t *test) {
    char shown[65] = {0};
    const int64_t written = since_open(test, false);
    since_show(test, shown);
    since_step_list(test, SINCE_OTHER);
    approval_kit_restart(test);
    since_step_list(test, SINCE_OLD);
    since_finish_shown(test, shown, written);
}

static void t_since_new_revision_after_back(ctest_t *test) {
    int64_t written;
    (void)since_open(test, false);
    since_step_list(test, SINCE_OTHER);
    since_step_list(test, SINCE_OLD);
    since_wait(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Come and sing\""));
    written = since_time_of_last(EDITORIAL_POST_DRAFTED);
    composed_kit_schedule(test, SINCE_DUE);
    since_run(test, 1, SINCE_PHOTO);
    since_check_asked_from(test, written);
}

static void since_story_a_new_yes(ctest_t *test, bool is_composed) {
    int64_t written;
    (void)since_open(test, is_composed);
    CHECK(test, approval_kit_approve(test));
    since_wait(test);
    since_list(test, SINCE_OTHER, NULL);
    since_wait(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Come and sing\""));
    written = since_time_of_last(EDITORIAL_POST_DRAFTED);
    since_wait(test);
    composed_kit_schedule(test, SINCE_DUE);
    since_run(test, 1, SINCE_PHOTO);
    since_check_asked_from(test, written);
}

static void since_story_restart(ctest_t *test, bool is_composed) {
    const int64_t written = since_open(test, is_composed);
    since_wait(test);
    composed_kit_schedule(test, SINCE_DUE);
    since_list(test, SINCE_OLD, SINCE_WIDE);
    approval_kit_restart(test);
    since_run(test, 1, SINCE_PHOTO);
    since_check_asked_from(test, written);
}

static void since_story_correction_asks_nothing(ctest_t *test, bool is_composed) {
    since_give_rights(EDITORIAL_CHAN_CAN_EDIT);
    (void)since_open(test, is_composed);
    since_give_rights(0);
    composed_kit_schedule(test, SINCE_DUE);
    since_run(test, 1, SINCE_PHOTO);
    since_wait(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Come and sing\""));
    since_wait(test);
    CHECK(test, approval_kit_approve(test));
    since_run(test, 1, "Come and sing");
    CHECK_EQ_U64(test, since_count("bytes=0-0"), 1);
    CHECK(test, since_count("Come and sing") > 0u);
}

static void since_story_too_large(ctest_t *test, bool is_composed) {
    (void)since_open(test, is_composed);
    since_fail_answers(CHAN_PICTURE_DRIVER_TOO_LARGE);
    composed_kit_schedule(test, SINCE_DUE);
    since_run(test, CHAN_SYNC_PICTURE_TRIES, NULL);
    CHECK_EQ_U64(test, since_count("bytes=0-0"), CHAN_SYNC_PICTURE_TRIES);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says("the picture store gave no answer"));
}

static void since_story_prefix(ctest_t *test, const char *base, const char *stored, const char *asked) {
    (void)since_open(test, false);
    CHECK_EQ_I64(test, e2e_set_image_base(approval_kit_bench(), base), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_image_prefix(approval_kit_bench(), SINCE_CHANNEL, "jpeg/*.jpeg"), EVSTEP_DONE);
    since_list(test, stored, NULL);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Come and sing\""));
    composed_kit_schedule(test, SINCE_DUE);
    since_run(test, 1, SINCE_PHOTO);
    CHECK_EQ_U64(test, since_count("bytes=0-0"), 1);
    CHECK(test, since_count(asked) > 0u);
}

static void t_since_prefix_base_without_path(ctest_t *test) {
    since_story_prefix(test, "https://media.example.test/", "https://media.example.test/poster.png", "/jpeg/poster.png.jpeg");
}

static void t_since_prefix_base_with_path(ctest_t *test) {
    since_story_prefix(test, "https://media.example.test/club", "https://media.example.test/club/poster.png",
                       "/club/jpeg/poster.png.jpeg");
}

static void t_since_three_pictures_go_once(ctest_t *test) {
    uint64_t last_go = 0;
    uint32_t calls = 0;
    since_reset();
    approval_kit_open(test, 5u, 1u | 2u | 8u | 32u | EDITORIAL_CHAN_ASKS_PICTURE);
    approval_kit_draft_pictures(test, 5u, 3u);
    composed_kit_schedule(test, SINCE_DUE);
    since_run_calls(test, &last_go, &calls);
    CHECK_EQ_U64(test, since_count("bytes=0-0"), 3);
    CHECK_EQ_U64(test, calls, 6);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
}

static void t_since_unused_after_calendar(ctest_t *test) {
    since_story_unused_after_the_yes(test, false);
}

static void t_since_unused_after_composed(ctest_t *test) {
    since_story_unused_after_the_yes(test, true);
}

static void t_since_back_calendar(ctest_t *test) {
    since_story_there_and_back(test, false);
}

static void t_since_back_composed(ctest_t *test) {
    since_story_there_and_back(test, true);
}

static void t_since_shown_calendar(ctest_t *test) {
    since_story_shown_then_approved(test, false);
}

static void t_since_shown_composed(ctest_t *test) {
    since_story_shown_then_approved(test, true);
}

static void t_since_new_yes_calendar(ctest_t *test) {
    since_story_a_new_yes(test, false);
}

static void t_since_new_yes_composed(ctest_t *test) {
    since_story_a_new_yes(test, true);
}

static void t_since_restart_calendar(ctest_t *test) {
    since_story_restart(test, false);
}

static void t_since_restart_composed(ctest_t *test) {
    since_story_restart(test, true);
}

static void t_since_correction_calendar(ctest_t *test) {
    since_story_correction_asks_nothing(test, false);
}

static void t_since_correction_composed(ctest_t *test) {
    since_story_correction_asks_nothing(test, true);
}

static void t_since_too_large_five_times(ctest_t *test) {
    since_story_too_large(test, false);
}

static void t_since_replaced_and_back_calendar(ctest_t *test) {
    since_story_replaced_and_back(test, false);
}

static void t_since_replaced_and_back_composed(ctest_t *test) {
    since_story_replaced_and_back(test, true);
}

static void t_since_second_set_again_calendar(ctest_t *test) {
    since_story_second_set_again(test, false);
}

static void t_since_second_set_again_composed(ctest_t *test) {
    since_story_second_set_again(test, true);
}

static void since_event_goes_and_returns(ctest_t *test, const char *own) {
    uint8_t event_id[CALENDAR_ID_BYTES];
    since_wait(test);
    posting_bench_id(event_id, 0x20u, APPROVAL_KIT_EVENT);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_CALENDAR_EVENT_REMOVED, event_id, sizeof event_id), EVSTEP_DONE);
    since_wait(test);
    e2e_drain_editorial(approval_kit_bench(), 1u);
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_WITHDRAWN_STATE);
    approval_kit_event(test, APPROVAL_KIT_START, 1);
    approval_kit_name(test, "Winter Show");
    approval_kit_slug(test, "winter-show-01-15");
    since_wait(test);
    since_list(test, own, NULL);
    e2e_drain_editorial(approval_kit_bench(), 1u);
}

static void since_story_event_gone_and_back(ctest_t *test, const char *own) {
    (void)since_open(test, false);
    composed_kit_schedule(test, SINCE_DUE);
    since_event_goes_and_returns(test, own);
    since_run(test, 0, NULL);
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_WITHDRAWN_STATE);
    CHECK_EQ_U64(test, since_count("bytes=0-0"), 0);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
}

static void t_since_event_back_same_picture(ctest_t *test) {
    since_story_event_gone_and_back(test, SINCE_OLD);
}

static void t_since_event_back_other_picture(ctest_t *test) {
    since_story_event_gone_and_back(test, SINCE_OTHER);
}

CTEST_SUITE("posting_picture_since_system",
            {"event_back_same_picture", t_since_event_back_same_picture},
            {"event_back_other_picture", t_since_event_back_other_picture},
            {"unused_after_calendar", t_since_unused_after_calendar},
            {"unused_after_composed", t_since_unused_after_composed},
            {"back_calendar", t_since_back_calendar},
            {"back_composed", t_since_back_composed},
            {"shown_calendar", t_since_shown_calendar},
            {"shown_composed", t_since_shown_composed},
            {"new_yes_calendar", t_since_new_yes_calendar},
            {"new_yes_composed", t_since_new_yes_composed},
            {"restart_calendar", t_since_restart_calendar},
            {"restart_composed", t_since_restart_composed},
            {"replaced_and_back_calendar", t_since_replaced_and_back_calendar},
            {"replaced_and_back_composed", t_since_replaced_and_back_composed},
            {"second_set_again_calendar", t_since_second_set_again_calendar},
            {"second_set_again_composed", t_since_second_set_again_composed},
            {"emptied_and_back", t_since_emptied_and_back},
            {"restart_between_the_lists", t_since_restart_between_the_lists},
            {"new_revision_after_back", t_since_new_revision_after_back},
            {"correction_calendar", t_since_correction_calendar},
            {"correction_composed", t_since_correction_composed},
            {"too_large_five_times", t_since_too_large_five_times},
            {"three_pictures_go_once", t_since_three_pictures_go_once},
            {"prefix_base_without_path", t_since_prefix_base_without_path},
            {"prefix_base_with_path", t_since_prefix_base_with_path})
